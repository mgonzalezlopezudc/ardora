# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise the failure controls without running OMNeT++."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from showcases.observatoryxiii.run import CASES, MATRIX, TER, SAT, DTN
from showcases.observatoryxiii.study import OFFERS, SECOND, packets, resilience, scores


def coastal_trace():
    events, radio = [], []
    for request, ((origin, scan), sent) in enumerate(OFFERS.items(), start=1):
        wire = (struct.pack(">BIQQH", 1, origin, scan, sent * 10**9, 10) + f"HIGH{origin:06}".encode()).hex()
        common = dict(source_id=origin, sequence=scan, wire_hex=wire)
        events.append(dict(**common, event="sent", time_ticks=sent * SECOND, bearer="acoustic", ready_mask="1"))
        events.append(dict(**common, event="admission", time_ticks=sent * SECOND + SECOND // 2, bearer=""))
        events.append(dict(**common, event="handoff", time_ticks=(sent + 1) * SECOND,
                           request_id=request, bearer="ter", ready_mask="14"))
        radio.append(dict(**common, event="receipt", time_ticks=(sent + 2) * SECOND, bearer=""))
        events.append(dict(**common, event="completion", time_ticks=(sent + 2) * SECOND,
                           request_id=request, bearer="ter", result="0"))
    return events, radio


class CaptureTest(unittest.TestCase):
    def test_six_observations_three_sites(self):
        events, radio = coastal_trace()
        results = scores(packets("Healthy", events, radio, []))
        self.assertEqual(results["received"], 6)
        self.assertAlmostEqual(results["warning_delay_s"], 8)
        self.assertAlmostEqual(results["fresh_fraction"], 60 / 180)

    def test_missing_duplicate_and_wrong_sink(self):
        events, radio = coastal_trace()
        for receipts, bundles in ((radio[:-1], []), (radio + radio[:1], []), (radio[1:], radio[:1])):
            with self.assertRaises(ValueError):
                packets("Healthy", events, receipts, bundles)

    def test_mutated_bytes_and_exclusive_deadline(self):
        events, radio = coastal_trace()
        for field in ({"wire_hex": "00"}, {"time_ticks": 103 * SECOND}):
            with self.assertRaises(ValueError):
                packets("Healthy", events, [dict(radio[0], **field), *radio[1:]], [])

    def test_readiness_and_completion(self):
        for index, field in ((2, {"ready_mask": "2"}), (3, {"request_id": "unpaired"})):
            events, radio = coastal_trace()
            events[index].update(field)
            with self.assertRaises(ValueError):
                packets("Healthy", events, radio, [])

    def test_overtaken_packet_cannot_reset_age(self):
        events, radio = coastal_trace()
        rows = packets("Healthy", events, radio, [])
        for row in rows:
            row["receipt_ps"] = None
        empty = scores(rows)
        self.assertIsNone(empty["mean_information_age_s"])
        self.assertEqual(empty["defined_fraction"], 0)
        rows[0]["receipt_ps"] = 96 * SECOND
        rows[3]["receipt_ps"] = 76 * SECOND
        result = scores(rows)
        self.assertEqual(result["overtaken"], 1)
        self.assertIsNone(result["warning_delay_s"])
        self.assertAlmostEqual(result["defined_fraction"], 47 / 180)
        self.assertAlmostEqual(result["fresh_fraction"], 11 / 180)
        self.assertAlmostEqual(result["mean_information_age_s"], (1 + 48) / 2)


class ProbabilityTest(unittest.TestCase):
    def test_probability_uses_only_permanent_outages(self):
        # A synthetic backup delivers only one observation. It can change the
        # packet statistic while leaving the three-site warning unavailable.
        rows = []
        for case in CASES:
            mask = MATRIX.get(case, 0)
            full = mask & (TER | DTN)
            rows.append(dict(case=case, delivery_fraction=1 if full else 1/6 if mask & SAT else 0,
                             warning_delay_s=10 if mask & TER else 35 if full else None))
        results = resilience(rows)
        def select(q, dependence, services):
            return next(r for r in results if (r["outage_probability"], r["dependence"], r["services"])
                        == (q, dependence, services))

        all_paths = select(.1, "independent", "all")
        self.assertAlmostEqual(all_paths["delivery_probability"], .99 + .01 * .9 / 6)
        self.assertAlmostEqual(all_paths["warning_probability"], .99)
        self.assertAlmostEqual(all_paths["warning_within_20s_probability"], .9)
        self.assertAlmostEqual(select(.1, "shared", "all")["warning_probability"], .9)
        self.assertIsNone(select(1, "independent", "all")["mean_delay_given_warning_s"])
        with self.assertRaises(ValueError):
            resilience(rows[:-1] + rows[:1])


if __name__ == "__main__":
    unittest.main()
