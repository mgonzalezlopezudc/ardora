# SPDX-License-Identifier: LGPL-3.0-or-later
"""Regression checks for the matched Observatory V archive."""
import csv
import importlib.util
import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "audit/ocean/v"
SPEC = importlib.util.spec_from_file_location("campaign", ROOT/"showcases/observatoryv/verify.py")
CAMPAIGN = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CAMPAIGN)


class ObservatoryV(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with (DATA/"runs.csv").open() as stream:
            cls.rows = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(stream)]

    def test_pairs(self):
        manifest = json.loads((DATA/"manifest.json").read_text())
        self.assertEqual(manifest["seeds"], list(range(800, 812)))
        self.assertEqual(manifest["days"], 180)
        CAMPAIGN.inventory(self.rows, 180, range(800, 812))
        for i in range(0, 48, 4):
            block = self.rows[i:i+4]
            for k in ("initial", "supply"):
                self.assertEqual(len({r[k] for r in block}), 1)
            for k in ("samples", "attempts", "receipts", "fresh", "radio"):
                self.assertEqual(block[1][k], block[2][k])

    def test_mutations(self):
        with self.assertRaises(ValueError):
            CAMPAIGN.inventory(self.rows[:-1], 180, range(800, 812))
        for k, value in (("hits", .5), ("receipts", 0.), ("retries", 1e9),
                         ("fresh", 1e9), ("radio", 0.), ("minimum", 19.)):
            changed = [dict(self.rows[0], **{k: value}), *self.rows[1:]]
            with self.subTest(field=k), self.assertRaises(ValueError):
                CAMPAIGN.inventory(changed, 180, range(800, 812))

    def test_reference(self):
        with (DATA/"timeline.csv").open() as stream:
            points = list(csv.DictReader(stream))
        self.assertEqual(len(points), 180*72)
        for k in ("fresh", "receipts"):
            self.assertEqual(sum(int(p[k]) for p in points), self.rows[3][k])
        self.assertEqual(sum(int(p["onset_sector_plus_one"]) > 0 for p in points), 180)
        with (DATA/"track.csv").open() as stream:
            track = list(csv.DictReader(stream))
        self.assertEqual([(int(p["tick"]), int(p["sector"])) for p in track],
                         [(i, j) for i in range(144) for j in range(16)])
        self.assertTrue(any(float(p["vx"]) or float(p["vy"]) for p in track))
