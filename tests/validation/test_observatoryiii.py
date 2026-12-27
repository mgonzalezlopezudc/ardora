# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent inventory, accounting and inference checks on Observatory III."""

import csv
import json
import math
import statistics
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "audit/ocean/iii/evidence"
DESIGN = json.loads((ROOT / "showcases/observatoryiii/design.json").read_text())


def rows(name):
    with (DATA / (name + ".csv")).open() as stream:
        return list(csv.DictReader(stream))


class ObservatoryIII(unittest.TestCase):
    def test_inventory_and_conservation(self):
        names = set()
        for stage in ("controls", "scale", "fit", "development", "holdout", "replay"):
            expected = json.loads((DATA / (stage + ".expected.json")).read_text())
            actual = rows(stage)
            self.assertEqual([r["name"] for r in actual], [p["name"] for p in expected])
            self.assertEqual([r["name"] for r in rows(stage + ".cost")], [p["name"] for p in expected])
            for p, r in zip(expected, actual, strict=True):
                self.assertNotIn(r["name"], names)
                names.add(r["name"])
                for key, value in p.items():
                    self.assertEqual(str(value), r[key])

                def total(*keys, row=r):
                    return sum(float(row.get(key) or 0) for key in keys)

                self.assertEqual(total("offered"), total("pending", "expired", "delivered"))
                self.assertEqual(total("sent"), total("received", "lost", "inflight"))
                self.assertEqual(total("active"), p["sites"])
                self.assertEqual(total("cells"), p["sites"] * p["hours"] * 3)
                self.assertEqual(total("done", "missed"), p["vehicles"] * math.ceil(p["hours"] / 3))
                self.assertAlmostEqual(
                    total("inputJ"), total("acceptedJ", "rejectedJ", "conversionJ"), delta=0.0001
                )
                self.assertAlmostEqual(
                    total("vehicleJ", "remainingJ"), 240000 * p["vehicles"] + total("acceptedJ"), delta=0.0001
                )
                self.assertEqual(bool(r["meanLatency"]), total("hits") > 0)
                self.assertEqual(bool(r["recall"]), total("episodes") > 0)
                self.assertEqual(bool(r["perDelivery"]), total("delivered") > 0)
        self.assertEqual(len(names), 739)

    def test_holdout_means_and_decisions(self):
        results = rows("holdout")
        index = {(int(r["trial"]), r["policy"] + "-" + r["sampling"], r["fast"]): r for r in results}
        seeds = range(*DESIGN["holdout"]["seeds"])
        self.assertEqual(
            set(index), {(s, p, f) for s in seeds for p in DESIGN["policies"] for f in ("True", "False")}
        )
        self.assertEqual(len(results), len(index))
        intervals = rows("intervals")
        self.assertEqual(len(intervals), 78)
        coverage = json.loads((DATA / "coverage.json").read_text())
        self.assertLess(coverage["rare"], DESIGN["bootstrap"]["minimumCoverage"])
        for row in intervals:
            metric, policy = row["metric"], row["policy"]
            if row["model"] == "fast-packet":
                diffs = []
                for seed in seeds:
                    x = float(index[seed, policy, "False"][metric])
                    y = float(index[seed, policy, "True"][metric])
                    diffs.append((y - x) / x if metric == "perDelivery" else y - x)
            else:
                first, second = policy.split(" minus ")
                fast = str(row["model"] == "fast")
                diffs = [
                    float(index[s, first, fast][metric]) - float(index[s, second, fast][metric]) for s in seeds
                ]
                self.assertEqual(row["rank"], "open")
            self.assertAlmostEqual(statistics.mean(diffs), float(row["mean"]), delta=1e-10)
            sparse = sum(x != 0 for x in diffs) < DESIGN["bootstrap"]["minimumNonzero"]
            gate = "constant" if min(diffs) == max(diffs) else "sparse" if sparse else "coverage"
            self.assertEqual(row["decision"], "inconclusive-" + gate)

    def test_cutoff_and_out_of_order_receipt(self):
        # A late older packet cannot overwrite the more recent estimate.
        # Both packets arrived after the first scoring cell.
        import subprocess
        import sys

        script = """
from replay import examine
def event(kind,t,seq):
    return dict(event=kind,seconds=str(t),source='0',target=str(seq),a='12000')
history=[event('offer',0,1),event('offer',1200,2),event('shore',1800,2),
         event('shore',1801,1),event('offer',85200,3),event('shore',86400,3)]
if examine(history)!=12:
    raise ValueError('Replay violated acquisition order, freshness or cutoff')
"""
        subprocess.run([sys.executable, "-c", script], cwd=ROOT / "showcases/observatoryiii", check=True)
