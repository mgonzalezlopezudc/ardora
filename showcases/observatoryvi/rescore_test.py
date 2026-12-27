import math
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from rescore import _match, inference, rescore, should_stop


class RescoreTest(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        self.write_rows("events.csv", [(0, 10, 0)])

    def write_rows(self, name, rows):
        (self.folder / name).write_text("".join(
            ",".join(map(str, row)) + "\n" for row in rows
        ))

    def score(self, highs, reference=False):
        self.write_rows("high.csv", highs)
        return rescore(self.folder, 1, reference)

    def test_fifo_and_lowest_site_witness(self):
        # Sites 8 and 25 can both corroborate site 16, but only 25 is inside the patch.
        lower = (10, 8, 10)
        inside = (10, 25, 10)
        trigger = (10, 16, 10)
        self.assertEqual(self.score([inside, lower, trigger]), {"hits": 0, "alerts": 1})
        self.assertEqual(self.score([inside, trigger, lower]), {"hits": 1, "alerts": 1})

    def test_warning_age_and_moving_patch(self):
        self.assertEqual(self.score([(11, 21, 11), (12, 22, 12)]), {"hits": 1, "alerts": 1})
        self.assertEqual(self.score([(11, 21, 11), (13, 22, 13)]), {"hits": 0, "alerts": 0})
        self.assertEqual(self.score([(10, 21, 10), (11, 22, 11)]), {"hits": 0, "alerts": 1})

    def test_event_match_window_boundaries(self):
        patches = {(0, 10): [(0, 10, 0)]}
        for end, expected in ((10, set()), (11, {0}), (22, {0}), (23, set())):
            hits = set()
            _match(patches, hits, 0, 17, 10, end)
            self.assertEqual(hits, expected)

    def test_warning_cooldown_boundary_and_reordered_high(self):
        early = [(10, 17, 10), (11, 18, 10), (16, 17, 16), (16, 18, 16)]
        self.assertEqual(self.score(early), {"hits": 1, "alerts": 1})
        self.assertEqual(self.score(early + [(17, 17, 15)]), {"hits": 1, "alerts": 1})
        self.assertEqual(self.score(early + [(17, 17, 17)]), {"hits": 1, "alerts": 2})

    def test_neighbors_stay_within_sector_and_grid(self):
        self.assertEqual(self.score([(10, 7, 10), (10, 8, 10)]), {"hits": 0, "alerts": 0})
        self.assertEqual(self.score([(10, 63, 10), (10, 64, 10)]), {"hits": 0, "alerts": 0})

    def test_exclusive_alert_horizon(self):
        self.assertEqual(self.score([(70, 17, 70), (70, 18, 70)]), {"hits": 0, "alerts": 1})
        self.assertEqual(self.score([(71, 17, 71), (71, 18, 71)]), {"hits": 0, "alerts": 0})

    def test_freshness_counts_newest_receipt_at_each_slot_end(self):
        self.write_rows("receipts.csv", [
            (0, 17, 0), (4, 17, 2), (5, 17, 1), (8, 22, 0), (71, 30, 70),
        ])
        self.assertEqual(self.score([], reference=True), {"hits": 0, "alerts": 0, "fresh": 19})

    def test_low_receipt_does_not_remove_high_witness(self):
        first_high, second_high = (10, 17, 10), (11, 18, 11)
        self.write_rows("receipts.csv", [first_high, (11, 17, 11), second_high])
        self.assertEqual(self.score([first_high, second_high], reference=True),
                         {"hits": 1, "alerts": 1, "fresh": 25})

    def test_mutated_nonreference_receipt_changes_score(self):
        original = self.score([(10, 17, 10), (11, 18, 11)])
        mutated = self.score([(10, 17, 10), (11, 20, 11)])
        self.assertEqual(original, {"hits": 1, "alerts": 1})
        self.assertEqual(mutated, {"hits": 0, "alerts": 0})

    def test_invalid_evidence(self):
        for rows in ([(9, 0, 0)], [(9, 0, 10)], [(10, 2048, 10)], [(72, 0, 72)],
                     [(10, 0, 10), (9, 1, 9)], [(10, 0, 10), (11, 0, 10)], [(9, 0)]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                self.score(rows)
        self.write_rows("events.csv", [(0, 72, 0)])
        with self.assertRaises(ValueError):
            self.score([])


class InferenceTest(unittest.TestCase):
    @staticmethod
    def rows(count):
        return [
            {"seed": 900 + offset, "policy": policy, "hits": hits}
            for offset in range(count)
            for policy, hits in (("P0", 300 - offset), ("P1", 301), ("P2", 300 - offset))
        ]

    def test_paired_contrasts(self):
        intervals = inference(self.rows(8))
        for index, direction in enumerate((1, -1)):
            self.assertAlmostEqual(intervals[index]["mean"], direction * 4.5 / 365)
            self.assertAlmostEqual(intervals[index]["half"], 3.6358074219539622 * math.sqrt(6 / 8) / 365)
        self.assertTrue(should_stop(intervals))
        self.assertTrue(should_stop(inference(self.rows(16))))
        at_budget = self.rows(32)
        self.assertTrue(should_stop(inference(at_budget)))
        at_budget[-2]["hits"] = 0
        self.assertFalse(should_stop(inference(at_budget)))

    def test_zero_variance_and_precision_threshold(self):
        rows = self.rows(8)
        for row in rows:
            row["hits"] = 1 if row["policy"] == "P1" else 0
        intervals = inference(rows)
        self.assertEqual([interval["half"] for interval in intervals], [0, 0])
        self.assertFalse(should_stop(intervals))
        self.assertTrue(should_stop([{"half": 0.02}, {"half": 0.02}]))
        self.assertFalse(should_stop([{"half": 0.02}, {"half": 0.02000001}]))

    def test_incomplete_or_duplicate_seed_blocks(self):
        rows = self.rows(8)
        with self.assertRaises(ValueError):
            inference(rows[:-1])
        with self.assertRaises(ValueError):
            inference(rows[:-1] + [rows[-2]])
        with self.assertRaises(ValueError):
            inference([{**row, "seed": row["seed"] - 1} for row in rows])


if __name__ == "__main__":
    unittest.main()
