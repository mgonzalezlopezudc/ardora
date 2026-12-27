# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check the frozen Observatory IV campaign without running the simulators."""

import csv
import hashlib
import json
import math
import statistics
import unittest
from pathlib import Path

DATA = Path(__file__).resolve().parents[2] / "audit/ocean/iv"


class ObservatoryIV(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with (DATA / "runs.csv").open() as stream:
            cls.rows = [{k: float(v) for k, v in row.items()} for row in csv.DictReader(stream)]
        cls.inference = json.loads((DATA / "inference.json").read_text())

    def test_inventory_and_budgets(self):
        manifest = json.loads((DATA / "manifest.json").read_text())
        cases = [[seed, policy] for seed in range(700, 730) for policy in range(3)]
        self.assertEqual(cases, manifest["expected"])
        self.assertEqual(cases, [[r["seed"], r["policy"]] for r in self.rows])
        digest = hashlib.sha256((DATA / "window/sites.csv").read_bytes()).hexdigest()
        self.assertEqual(digest, manifest["sha256"]["sites.csv"])
        for r in self.rows:
            self.assertEqual(r["days"], 90)
            self.assertEqual(r["episodes"], 90)
            self.assertEqual(r["tasks"] + r["emergencies"] + r["held"], 5760)
            self.assertGreaterEqual(r["clearance"], 2.30)
            self.assertLessEqual(r["receipts"], r["offers"])
            self.assertAlmostEqual(r["initial"] + r["generation"], r["load"] + r["spill"] + r["final"], delta=1e-5)
            self.assertAlmostEqual(r["relayFinal"] + r["relayLoad"] + r["spillRelay"], 6400, delta=1e-5)
            self.assertAlmostEqual(r["vehicleFinal"] + r["vehicleLoad"], r["dc"] + 1920000, delta=1e-4)
            self.assertAlmostEqual(r["dc"] + r["conversion"] + r["rejected"], r["dock"], delta=1e-4)

    def test_simultaneous_intervals(self):
        radius = math.sqrt(2 * math.log(2 * 6 / 0.05) / 30)
        denominators = {"fresh": 512 * 72 * 90, "hits": 90, "offline": 512}
        contrasts = self.inference["contrasts"]
        self.assertCountEqual([(c["metric"], c["policy"]) for c in contrasts],
                              [(k, p) for k in denominators for p in (1, 2)])
        for c in contrasts:
            k, p = c["metric"], c["policy"]
            self.assertEqual(c["minus"], p - 1)
            mean = statistics.mean((self.rows[i][k] - self.rows[i-1][k]) / denominators[k]
                                   for i in range(p, 90, 3))
            self.assertAlmostEqual(c["mean"], mean)
            self.assertAlmostEqual(c["low"], max(-1, mean - radius))
            self.assertAlmostEqual(c["high"], min(1, mean + radius))
            self.assertEqual(c["direction"], "lower" if mean < -radius else "higher" if mean > radius else "unresolved")

    def test_shared_outage(self):
        for r in self.rows:
            interrupted = r["seed"] == 704
            self.assertEqual(r["outage"], interrupted)
            self.assertEqual(r["blocked362"], r["eligible362"] if interrupted else 0)
            self.assertEqual(r["received362"] + r["blocked362"], r["eligible362"])
        self.assertEqual(self.inference["trials"], 30)
        self.assertEqual(self.inference["interruptions"], 1)
        low, high = self.inference["outage95"]
        self.assertAlmostEqual(1 - (1 - low)**30, 0.025)
        self.assertAlmostEqual((1 - high)**30 + 30 * high * (1 - high)**29, 0.025)
