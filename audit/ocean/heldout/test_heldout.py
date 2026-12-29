# SPDX-License-Identifier: LGPL-3.0-or-later
"""Network-free checks for the measured availability and notification studies."""

import csv
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import askotiming
import asuna


HERE = Path(__file__).resolve().parent


class AvailabilityTests(unittest.TestCase):
    def test_scoring_recovers_recorded_report(self):
        rows = asuna.read_pairs(HERE / "asuna-pairs.csv")
        report = asuna.compare(rows)
        # JSON normalizes integer object keys into strings.
        expected = json.loads((HERE / "asuna-results.json").read_text())
        self.assertEqual(json.loads(json.dumps(report)), expected)
        primary = report["results"]["adjacent"][30]["sesimbra"]
        self.assertEqual(primary["pairs"], 35_487)
        self.assertLess(primary["brier_always_down"], primary["brier_repeat_last"])
        self.assertLess(primary["brier_repeat_last"], primary["brier_conditioned"])
        self.assertLess(primary["brier_conditioned"], primary["brier_constant"])

    def test_known_directional_probability_and_brier(self):
        forecast = asuna.fit((3, 1, 0, 4))
        self.assertEqual(forecast, (0.625, 0.25, 1.0))
        evaluation = asuna.evaluate((1, 1, 1, 1), forecast)
        self.assertEqual(evaluation["availability_after_down"], 0.5)
        self.assertEqual(evaluation["brier_conditioned"], 0.40625)
        self.assertEqual(evaluation["brier_repeat_last"], 0.5)

    def test_missing_duplicate_and_bad_denominator(self):
        with (HERE / "asuna-pairs.csv").open(newline="") as stream:
            pairs = list(csv.reader(stream))
        invalid_count = pairs[1][:]
        invalid_count[-1] = str(int(invalid_count[-1]) + 1)
        with TemporaryDirectory() as work:
            path = Path(work) / "pairs.csv"
            for rows in (pairs[:-1], [*pairs, pairs[1]], [pairs[0], invalid_count, *pairs[2:]]):
                with path.open("w", newline="") as stream:
                    csv.writer(stream).writerows(rows)
                with self.assertRaises(ValueError):
                    asuna.read_pairs(path)

    def test_capability_diagonal_direction_and_topology_boundary(self):
        try:
            import numpy as np
        except ImportError:
            self.skipTest("raw extraction control needs NumPy")
        # Only 0->1 is adjacent. The reverse directed link is also capable;
        # the third node's measurements and diagonal entries are excluded.
        tech = np.tile([[1], [1], [0]], (3, 1, 1))
        adj = np.zeros((3, 3, 3), dtype=np.uint8)
        adj[:, 0, 1] = 1
        top = np.ones((3, 3, 3, 1), dtype=np.uint8)
        top[:, 0, 1, 0] = [0, 1, 1]
        top[:, 1, 0, 0] = [1, 0, 0]
        first = list(asuna.pair_rows("control", 1, top, adj, tech, (1,)))
        second = list(asuna.pair_rows("control", 2, 1 - top, adj, tech, (1,)))
        self.assertEqual(tuple(first[0][key] for key in asuna.COUNTS), (0, 1, 0, 1))
        self.assertEqual(tuple(first[1][key] for key in asuna.COUNTS), (1, 1, 1, 1))
        self.assertEqual(tuple(second[0][key] for key in asuna.COUNTS), (1, 0, 1, 0))


class TimingTests(unittest.TestCase):
    def test_log_windows_and_notification_type(self):
        prefix = b"1683853943033|FINE|org.arl.yoda.Physical/yoda@43:run|"
        start = prefix + b"RxFrameStartNtf:INFORM[type:#3 rxTime:23067530760 rxDuration:550000 detector:0.52]"
        other_type = start.replace(b"type:#3", b"type:#1")
        end = prefix + b"BadFrameNtf:INFORM[type:#3 rxTime:23067530759 rssi:-65.7 (8 bytes)]"
        self.assertEqual(askotiming.notifications([start, other_type, end], 1683853943033, 1683853943034),
                         ([(23067530760, 1683853943033, 550000)],
                          [(23067530759, 1683853943033, "bad_frame")]))
        self.assertEqual(askotiming.notifications([start, end], 0, 1683853943033), ([], []))

    def test_unique_paired_or_missing_and_ambiguous(self):
        starts = [(100, 1000, 550000), (200, 2000, 550000), (201, 2000, 550000),
                  (300, 3000, 550000), (400, 4000, 550000)]
        completions = [(90, 1500, "decode"), (202, 2500, "decode"), (300, 2999, "bad_frame"),
                       (400, 4500, "bad_frame"), (401, 4501, "decode"), (300, 5001, "decode")]
        matches, counts = askotiming.paired(starts, completions)
        self.assertEqual(matches, [("decode", 550000, 500, -10)])
        self.assertEqual(counts["starts_without_unique_completion"], 4)
        self.assertEqual(counts["completions_without_start"], 2)
        self.assertEqual(counts["ambiguous_completions"], 3)


if __name__ == "__main__":
    unittest.main()
