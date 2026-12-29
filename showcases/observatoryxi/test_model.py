# SPDX-License-Identifier: LGPL-3.0-or-later
"""Controls for the warning and freshness experiment."""
import csv
from dataclasses import replace
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from showcases.observatoryxi import model, run
from showcases.observatoryxi.model import Policy, detect, ix, transport


class TrafficTest(unittest.TestCase):
    def setUp(self):
        self.case = replace(ix.PRIMARY, link="open", capacity=1)

    def test_deadline_and_queue(self):
        for delay, expected in ((35, 1), (36, 0)):
            receipts, totals = transport(1, self.case, [(2, 0)], Policy(deadline=True),
                                         hold=lambda f: delay)
            self.assertEqual(len(receipts), expected)
            self.assertEqual(totals["expired"], 1 - expected)
            self.assertEqual(totals["queue_min"], expected * delay)
            self.assertEqual(totals["relay_uJ"], expected * model.FORWARD_UJ)
            self.assertEqual(totals["radio_uJ"], ix.ATTEMPT_UJ)

    def test_retry_uses_open_slot_and_preserves_identity(self):
        def link(frame, site, attempt):
            return attempt == 1

        flags = [(0, 0), (0, 1)]
        for delay, expected in ((33, 1), (34, 0)):
            receipts, totals = transport(1, self.case, flags, Policy(retry=True),
                                         link=link, hold=lambda f: delay)
            self.assertEqual((len(receipts), totals["retries"]), (expected, expected))
            self.assertEqual(totals["radio_uJ"], (2 + expected) * ix.ATTEMPT_UJ)
            self.assertEqual(totals["failed"], 2)
            if receipts:
                self.assertEqual(receipts[0][::2], (40, 0))
        _, totals = transport(1, replace(self.case, radio_uj=ix.ATTEMPT_UJ), flags,
                              Policy(retry=True), link=link, hold=lambda f: 0)
        self.assertEqual((totals["retries"], totals["retry_denied"]), (0, 1))

    def test_daily_budget_and_expiry(self):
        flags = [(0, 0), (1, 0), (2, 0), (72, 0)]
        case = replace(self.case, radio_uj=2 * ix.ATTEMPT_UJ)
        policy = Policy(deadline=True, relay_daily_uj=model.FORWARD_UJ)
        receipts, totals = transport(1, case, flags, policy, hold=lambda f: 45 if not f else 0)
        self.assertEqual(receipts, ((25, 0, 1, 1), (1445, 0, 72, 1)))
        self.assertEqual((totals["expired"], totals["denied"]), (1, 1))
        receipts, totals = transport(1, case, flags, policy, hold=lambda f: 0)
        self.assertEqual(receipts[0][0], 5)
        self.assertEqual(totals["relay_denied"], 1)

    def test_age_scheduler_uses_only_delivered_updates(self):
        priority = min((0, 1), key=lambda i: ix.draw(1, 1, "priority", i))
        flags = [(0, priority), (1, 0), (1, 1)]
        for delay, expected in ((0, 1 - priority), (25, priority)):
            receipts, _ = transport(1, self.case, flags, Policy(oldest_first=True),
                                    hold=lambda f: 0 if f else delay)
            self.assertEqual(next(i for _, i, f, _ in receipts if f == 1), expected)

    def test_invalid_input(self):
        for flags in ([(0, 0), (0, 0)], [(-1, 0)], [(2159, 0)], [(0, 64)]):
            with self.assertRaises(ValueError):
                transport(1, self.case, flags)


class DetectorTest(unittest.TestCase):
    def test_late_pair_and_cooldown(self):
        first = [(25, 0, 1, 1), (25, 1, 1, 1)]
        late = [(40, 0, 0, 1), (40, 1, 0, 1)]
        self.assertEqual(detect(first + late, "adaptive"), [])
        warnings = detect(first + late)
        self.assertEqual((warnings[0][0], len(warnings[0][2])), (40, 4))
        self.assertEqual(detect(first + [(41, i, 0, 1) for i in (0, 1)]), [])
        for minute, expected in ((159, 1), (160, 2)):
            triple = [(minute, i, 7, 1) for i in (0, 1, 8)]
            self.assertEqual(len(detect(first + late + triple)), expected)

    def test_missing_one_requires_distinct_adjacent_observations(self):
        first = [(5, 0, 0, 1), (5, 1, 0, 1)]
        for record, expected in (((25, 1, 1, 1), 1), ((25, 1, 0, 1), 0),
                                 ((40, 1, 2, 1), 0), ((25, 7, 1, 1), 0)):
            self.assertEqual(len(detect(first + [record], "tolerant")), expected)
            self.assertEqual(detect(first + [record]), [])
        with self.assertRaises(ValueError):
            detect([(25, 0, 1, 1), (20, 1, 1, 1)])

    def test_area_ignores_overtaking_and_unknown_time(self):
        records = [(model.HORIZON - 10, 0, 2159, 1)]
        self.assertEqual(run.age(records)["area_min2"], 150)
        late = [(model.HORIZON - 5, 0, 2158, 1)]
        self.assertEqual(run.age(records + late), run.age(records))
        self.assertEqual(run.age([])["defined_min"], 0)

    def test_changed_receipt_digest_fails_baseline(self):
        with run.references("development")["prompt"].open() as stream:
            reference = next(csv.DictReader(stream))
        case = ix.PANEL[0]
        patches, flags = model.SensorField(899, case).generate()
        records, ledger = transport(899, case, flags, hold=lambda f: 0)
        run.baseline(899, case, patches, flags, records, ledger, reference)
        with self.assertRaisesRegex(ValueError, "differs"):
            run.baseline(899, case, patches, flags, records[::-1], ledger, reference)

    def test_sector_outage_lasts_through_retry(self):
        link = run.channel.Channel(1, "sector", loss=1)
        records, totals = transport(1, ix.PRIMARY, [(0, 0), (0, 1)],
                                    Policy(retry=True), link=link, hold=lambda f: 0)
        self.assertEqual(records, ())
        self.assertEqual((totals["failed"], totals["retries"]), (4, 2))
        self.assertEqual(totals["radio_uJ"], 4 * ix.ATTEMPT_UJ)

    def test_workload_and_reference(self):
        with tempfile.TemporaryDirectory() as work:
            run.run(Path(work), False)
            self.assertTrue((Path(work) / "complete.json").is_file())


if __name__ == "__main__":
    unittest.main()
