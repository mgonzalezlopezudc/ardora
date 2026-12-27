# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check that the offline study, paired estimates and dashboard describe the same runs."""
import csv
import math
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "audit/ocean/deployment"
SHOW = ROOT / "showcases/observatoryfleet"
POLICIES = ("Periodic", "Adaptive", "Resilient")
SIZES = (128, 256, 512)


def rows(name):
    with (DATA / (name + ".csv")).open() as stream:
        return list(csv.DictReader(stream))


class FleetArchive(unittest.TestCase):
    def test_matched_deployments(self):
        trials = rows("trials")
        index = {(int(r["stations"]), int(r["seed"]), r["policy"]): r for r in trials}
        self.assertEqual(len(trials), 72)
        self.assertEqual(set(index), {(n, i, p) for n in SIZES for i in range(8) for p in POLICIES})
        schedules = [{index[n, i, p]["fronts"] for n in SIZES for p in POLICIES} for i in range(8)]
        self.assertTrue(all(len(s) == 1 for s in schedules))
        self.assertEqual(len(set.union(*schedules)), 8)
        controls = rows("controls")
        self.assertEqual(len(controls), 9)
        for policy in POLICIES:
            self.assertIn(index[512, 0, policy], controls)
        for row in trials + controls:
            with self.subTest(case=(row["stations"], row["seed"], row["policy"])):
                total = lambda keys: sum(float(row[k]) for k in keys.split())
                self.assertEqual(total("missions missed refused pending_jobs skipped"), 960)
                self.assertEqual(total("generated"), total("queued overflow dropped delivered pending_transfer"))
                self.assertEqual(total("collected"), total("delivered dropped pending_transfer"))
                self.assertEqual(total("pending_transfer"), 0)
                self.assertAlmostEqual(total("delivery"), total("delivered") / total("generated"))
                self.assertAlmostEqual(total("completion"), total("missions") / 960)
                self.assertAlmostEqual(total("detection") * 30, round(total("detection") * 30))

        metrics = "detection delivery coverage age_h rmse_C completion depleted J_per_delivery".split()
        pairs = rows("differences")
        self.assertEqual(len(pairs), 48)
        expected = {(n, a, b, k) for n in SIZES for a, b in zip(POLICIES, POLICIES[1:]) for k in metrics}
        for row in pairs:
            n, a, b, k = int(row["stations"]), row["baseline"], row["alternative"], row["metric"]
            expected.remove((n, a, b, k))
            before, after = ([float(index[n, i, p][k]) for i in range(8)] for p in (a, b))
            delta = [y - x for x, y in zip(before, after)]
            for key, value in (("baseline_mean", statistics.mean(before)), ("alternative_mean", statistics.mean(after)),
                               ("difference", statistics.mean(delta)), ("sd", statistics.stdev(delta)),
                               ("minimum", min(delta)), ("maximum", max(delta))):
                self.assertTrue(math.isclose(float(row[key]), value, abs_tol=1e-12), (row, key))
        self.assertFalse(expected)

    def test_dashboard_matches_trials(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "results.html"
            subprocess.run([sys.executable, SHOW / "dashboard.py", DATA / "trials.csv", output], check=True)
            self.assertEqual(output.read_bytes(), (SHOW / "doc/results.html").read_bytes())


if __name__ == "__main__":
    unittest.main()
