# SPDX-License-Identifier: LGPL-3.0-or-later
"""Offline controls for the chronological ASUNA study."""

import csv
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from audit.ocean.deployment import acoustic_forecast as study

HERE = Path(__file__).resolve().parent


class ForecastTests(unittest.TestCase):
    def test_fit_probabilities_and_empty_past_state(self):
        rows = [study.PairCounts("site", 1, 1, 2, "fit", 0, 21, 1, "within_block", (10, 0, 0, 10)),
                study.PairCounts("site", 1, 2, 1, "fit", 0, 21, 1, "within_block", (0, 0, 0, 20))]
        forecasts = study.fit_forecasts(rows)
        self.assertEqual(forecasts[1, 2]["pooled_constant"], (0.75, 0.75))
        self.assertEqual(forecasts[1, 2]["link_constant"], (0.625, 0.625))
        self.assertEqual(forecasts[1, 2]["link_state"], (12.5 / 30, 0.75))
        self.assertEqual(forecasts[2, 1]["link_state"][0], 0.875)
        self.assertEqual(study.squared_error((1, 2, 3, 4), (0, 1)), 5)

    def test_links_can_create_pooled_association_without_temporal_memory(self):
        first = study.centered_moments((81, 9, 9, 1))
        second = study.centered_moments((1, 9, 9, 81))
        self.assertEqual(study.correlation(study.asuna.combine([first, second])), 0)
        self.assertEqual(study.correlation(study.centered_moments((82, 18, 18, 82))), 0.64)
        self.assertIsNone(study.correlation(study.centered_moments((100, 0, 0, 0))))

    def test_fit_gap_and_block_boundaries(self):
        self.assertEqual(list(study.intervals(600)), [("fit", 0, 300), ("test", 360, 540), ("test", 540, 600)])
        self.assertEqual(study.target_offset(5, "within_block"), 5)
        self.assertEqual(study.target_offset(5, "same_targets"), 60)

    def test_extraction_respects_direction_and_excludes_gap_and_adjacent_blocks(self):
        try:
            import numpy as np
        except ImportError:
            self.skipTest("raw extraction control needs NumPy")
        tech = np.ones((600, 2, 1), dtype=np.uint8)
        adj = np.zeros((600, 2, 2), dtype=np.uint8)
        adj[:, 0, 1] = 1
        top = np.zeros((600, 2, 2, 1), dtype=np.uint8)
        top[:, 1, 0, 0] = 1
        top[300:360, 0, 1, 0] = 1
        top[539:541, 0, 1, 0] = 1
        with patch.dict(study.LINK_COUNTS, {"site": (1,)}):
            rows = list(study.count_pairs("site", 1, top, adj, tech))
        self.assertEqual({row.link for row in rows}, {(1, 2)})
        self.assertTrue(all(row.counts[3] == 0 for row in rows))
        by_start = {row.start_s: row for row in rows if row.lag_s == 1 and row.support == "within_block"}
        self.assertEqual(by_start[0].counts, (299, 0, 0, 0))
        self.assertEqual(by_start[360].counts, (178, 1, 0, 0))
        self.assertEqual(by_start[540].counts, (58, 0, 1, 0))

    def test_inventory_rejects_missing_duplicate_and_shifted_interval(self):
        with (HERE / "acoustic-pairs.csv").open(newline="") as stream:
            valid = list(csv.reader(stream))
        shifted = valid[1][:]
        shifted[5] = str(int(shifted[5]) + 1)
        shifted[6] = str(int(shifted[6]) + 1)
        with TemporaryDirectory() as work:
            path = Path(work) / "pairs.csv"
            for rows in (valid[:-1], [*valid, valid[1]], [valid[0], shifted, *valid[2:]]):
                with path.open("w", newline="") as stream:
                    csv.writer(stream).writerows(rows)
                with self.assertRaises(ValueError):
                    study.read_pairs(path)

    def test_replay_report_and_same_targets_across_ages(self):
        measured = study.read_pairs(HERE / "acoustic-pairs.csv")
        actual = study.evaluate(measured)
        expected = json.loads((HERE / "acoustic-results.json").read_text())
        self.assertEqual(json.loads(json.dumps(actual)), expected)
        for lags in actual["same_target_sensitivity"].values():
            self.assertEqual(len({(row["pairs"], row["available_targets"]) for row in lags.values()}), 1)
            self.assertEqual(len({row["brier"]["link_constant"] for row in lags.values()}), 1)
        west = actual["campaigns"]["werbellin"][study.PRIMARY_LAG_SECONDS]
        self.assertEqual(west["pairs"], 8280)
        self.assertLess(abs(west["within_link_block_correlation"]), 0.025)
        self.assertGreater(west["pooled_correlation"], 0.5)
        self.assertLess(west["brier"]["link_state"], west["brier"]["link_constant"])
        matched = actual["same_target_sensitivity"]["werbellin"][study.PRIMARY_LAG_SECONDS]
        self.assertGreater(matched["brier"]["link_state"], matched["brier"]["link_constant"])


if __name__ == "__main__":
    unittest.main()
