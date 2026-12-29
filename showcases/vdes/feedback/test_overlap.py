# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise the overlap evidence from independent packet and RF records."""
from copy import deepcopy
import gzip
from pathlib import Path
import tempfile
import unittest

from overlap import compare, evaluate, read, write_trials

EVIDENCE = Path(__file__).resolve().parents[3] / "audit/coexistence/overlap"


class OverlapTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as work:
            trace = Path(work) / "trace.events"
            trace.write_bytes(gzip.decompress((EVIDENCE / "trace.events.gz").read_bytes()))
            cls.trials = read(trace, 288)
        cls.rows = [evaluate(n, cls.trials[n], cls.trials[n - n % 8]) for n in range(288)]

    def test_published_comparisons(self):
        summary, selections = compare(self.rows)
        with tempfile.TemporaryDirectory() as work:
            for name, records in (("passes", self.rows), ("holdout", summary), ("selected", selections)):
                path = Path(work) / (name + ".csv")
                write_trials(records, path)
                self.assertEqual(path.read_bytes(), (EVIDENCE / path.name).read_bytes())

    def test_only_training_seeds_choose_the_monitor_and_power(self):
        rows = deepcopy(self.rows)
        for row in rows:
            if row["seed"] >= 817 and row["arm"].endswith("_half"):
                row["loss_first"] = 24
        before, after = compare(self.rows), compare(rows)
        self.assertEqual([r["arm"] for r in before[1]], [r["arm"] for r in after[1]])
        self.assertGreater(after[0][-1]["lost"], before[0][-1]["lost"])

    def test_incomplete_second_path(self):
        trial = deepcopy(self.trials[1])
        trial["air"].pop()
        with self.assertRaisesRegex(ValueError, "incomplete overlap"):
            evaluate(1, trial, self.trials[0])

    def test_duplicate_confirmation_and_absent_delivery(self):
        for event in ("outcome", "delivery"):
            with self.subTest(event=event):
                trial = deepcopy(self.trials[1])
                trial[event][-1] = trial[event][0]
                with self.assertRaisesRegex(ValueError, "unmatched satellite result"):
                    evaluate(1, trial, self.trials[0])

    def test_loss_on_an_exclusive_channel(self):
        trial = deepcopy(self.trials[2])
        trial["rx"].pop()
        with self.assertRaisesRegex(ValueError, "unexplained loss"):
            evaluate(2, trial, self.trials[0])

    def test_default_threshold_does_not_exercise_satellite_data(self):
        with tempfile.TemporaryDirectory() as work:
            trace = Path(work) / "threshold.events"
            trace.write_bytes(gzip.decompress((EVIDENCE / "threshold.events.gz").read_bytes()))
            controls = read(trace, 8)
        for n, control in controls.items():
            self.assertEqual(control["start"], self.trials[n]["start"])
            self.assertEqual(control["tx"], self.trials[n]["tx"])
            self.assertEqual(control["end"], self.trials[n]["end"])
            self.assertFalse(control["air"] or control["delivery"])
            self.assertEqual(len(control["rx"]), 48)
            self.assertEqual(sorted(control["outcome"]),
                             sorted((str(100 + 60*j), str(i), str(j), "0", str(100 + 60*j))
                                    for i in range(1 if n == 0 else 2) for j in range(1, 4)))
