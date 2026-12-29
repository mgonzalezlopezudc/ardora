# SPDX-License-Identifier: LGPL-3.0-or-later
"""Boundary tests plus a simulator-free replay of the retained native captures."""
import hashlib
import json
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from showcases.observatoryxiv.campaign import DESIGN, OUTAGES, POLICIES, ROOT, digest, windows
from showcases.observatoryxiv.native import capture, packets, scores
from showcases.observatoryxiv.run import compare_controls, table
from showcases.observatoryxiv.study import SECOND, choices, choose, counterfactual, matched_pairs
from showcases.observatoryxiii.test_study import coastal_trace


class PolicyTest(unittest.TestCase):
    def test_deadline_is_exclusive(self):
        for delta, reason in ((0, "deadline"), (1, "delay")):
            decision = choose("existing", 98 * SECOND, 0, 103 * SECOND + delta, None, 3000, 2)
            self.assertEqual(decision[1], reason)

    def test_bounded_wait_cannot_destroy_last_estimated_opportunity(self):
        action = choose("bounded", 0, 0, 13 * SECOND, None, 18000, 4)
        self.assertEqual(action, ("sat", "delay", None))
        action = choose("bounded", 0, 11 * SECOND - 1, 13 * SECOND, None, 18000, 4)
        self.assertEqual(action, ("wait", "bounded", 1))

    def test_memory_and_budget_thresholds(self):
        def choose_now(last, allowance):
            return choose("adaptive", 75 * SECOND, 3 * SECOND, 103 * SECOND, last, allowance, 12)

        self.assertEqual(choose_now(63 * SECOND, 6000), ("wait", "recent", 76 * SECOND))
        self.assertEqual(choose_now(63 * SECOND - 1, 6000), ("sat", "delay", None))
        self.assertEqual(choose_now(63 * SECOND, 5999), ("dtn", "energy", None))
        self.assertEqual(choose_now(None, 0), ("wait", "reserve", 103 * SECOND))

    def test_changed_future_must_preserve_choices(self):
        histories = {}
        for policy in POLICIES:
            past = dict(time_ps=64 * SECOND, action="wait")
            histories["NoCoast", policy] = histories["ShipDelay", policy] = [past]
            histories["CoastRestore", policy] = [dict(past), dict(time_ps=74 * SECOND, action="ter")]
        counterfactual(histories)
        histories["CoastRestore", "adaptive"][0]["action"] = "sat"
        with self.assertRaises(ValueError):
            counterfactual(histories)

    def test_contact_and_identity_checks(self):
        events, radio = coastal_trace()
        rows, duplicates = packets("Healthy", "existing", events, radio + [radio[0]], [])
        self.assertEqual((duplicates, scores(rows)["received"]), (1, 6))
        for bad, bundles in ((radio[:-1], []), (radio[1:], radio[:1]),
                             (radio + [dict(radio[0], wire_hex="00")], [])):
            with self.assertRaises(ValueError):
                packets("Healthy", "existing", events, bad, bundles)

    def test_local_satellite_expiry_cannot_retract_a_shore_receipt(self):
        events, radio = coastal_trace()
        events[2]["bearer"] = "sat"
        completion = events.pop(3)
        completion.update(bearer="sat", time_ticks=103 * SECOND, result="3")
        rows, _ = packets("Healthy", "existing", events + [completion], radio, [])
        self.assertEqual((rows[0]["outcome"], rows[0]["completion_result"]), ("delivered", 3))
        self.assertEqual(scores(rows)["received"], 6)
        completion["time_ticks"] -= 1
        with self.assertRaises(ValueError):
            packets("Healthy", "existing", events + [completion], radio, [])

    def test_matched_downtime_and_conditional_delay(self):
        for path in ("ter", "sat", "dtn"):
            distributions = [[windows(code, "existing")[path] for code in codes]
                             for codes in (OUTAGES, [key[0] * 3 for key in OUTAGES])]
            for distribution in distributions:
                self.assertEqual(sorted(distribution), [(64, 76)] * 4 + [(98, 110)] * 4)
        rows = [dict(scenario=c, policy=p, warning_delay_s={"EEE": 18, "EEL": 22}.get(c),
                     received=0, delivery_fraction=0, fresh_fraction=0, defined_fraction=0, duplicates=0,
                     sensor_modems_J=0, auv_modem_J=0, buoy_modem_J=0, ter_tx_J=0, sat_tx_J=0, attempt_mJ=0)
                for c, p in DESIGN]
        pairs, metrics = matched_pairs(rows)
        self.assertEqual(len(pairs), 32)
        self.assertEqual([(r["warning_probability"], r["mean_delay_given_warning_s"]) for r in metrics[:2]],
                         [(.25, 20), (.5, 18)])
        with self.assertRaises(ValueError):
            matched_pairs(rows[:-1])


class ArchiveTest(unittest.TestCase):
    def test_raw_native_captures(self):
        archive = ROOT / "audit/ocean/xiv"
        record = json.loads((archive / "record.json").read_text())
        for name, expected in record["outputs"].items():
            self.assertEqual(digest(archive / name), expected)
        compare_controls(archive)
        summary = table(archive / "summary.csv")
        packet_table = table(archive / "packets.csv")
        choice_table = table(archive / "choices.csv")
        histories = {}
        with tempfile.TemporaryDirectory() as temp, tarfile.open(archive / "raw.tar.gz") as tar:
            work = Path(temp)
            self.assertEqual(len(tar.getmembers()), len(DESIGN) * 4)
            for ((case, policy), run, metrics) in zip(DESIGN, record["runs"], summary, strict=True):
                config = "Wait" + case
                self.assertEqual((run["config"], run["policy"]), (config, policy))
                self.assertEqual((metrics["scenario"], metrics["policy"]), (case, policy))
                for name in (config + ".csv", config + "-dtn.csv", "choices.csv"):
                    raw = tar.extractfile(f"{case}/{policy}/{name}").read()
                    self.assertEqual(hashlib.sha256(raw).hexdigest(), run["captures"][name])
                    (work / name).write_bytes(raw)
                counters = tar.extractfile(f"{case}/{policy}/counters.txt").read().decode().splitlines()
                self.assertIn("scalar RecoveryNetwork.shore.app[0] expiredAtShore " +
                              metrics["expired_at_shore"], counters)
                self.assertIn("scalar RecoveryNetwork.gateway.app[0] remainingMilliJoules " +
                              metrics["remaining_mJ"], counters)
                events, radio = capture(work / f"{config}.csv")
                other, bundles = capture(work / f"{config}-dtn.csv")
                self.assertEqual(events, other)
                rows, duplicates = packets(case, policy, events, radio, bundles)
                self.assertEqual(duplicates, int(metrics["duplicates"]))
                trace = choices(work / "choices.csv", case, policy, rows)
                histories[case, policy] = trace
                for field, value in scores(rows).items():
                    self.assertEqual("" if value is None else str(round(value, 9)), metrics[field])
                for source, target in ((rows, packet_table), (trace, choice_table)):
                    for row in source:
                        displayed = target.pop(0)
                        expected = dict(scenario=case, policy=policy) | row
                        self.assertEqual({k: "" if v is None else str(v) for k, v in expected.items()}, displayed)
        self.assertFalse(packet_table or choice_table)
        counterfactual(histories)
