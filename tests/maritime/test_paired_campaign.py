"""Integrity checks for the shared paired research runner."""
import json
from pathlib import Path
import tempfile
import unittest

from paired_campaign import campaign, paired_interval, uniform


class CampaignTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.out = Path(tmp.name) / "results"
        self.source = Path(tmp.name) / "model.txt"
        self.source.write_text("original")
        self.design = {"channel": "acoustic"}
        self.calls = []

    def observation(self, seed):
        self.calls.append(seed)
        return {"seed": seed, "data": self.source.read_text()}

    def evaluate(self, run=None, seeds=(9, 3)):
        return campaign(self.out, self.design, [self.source], seeds, run or self.observation)

    def test_interrupted(self):
        def stop(seed):
            if seed == 3:
                raise RuntimeError("interrupted")
            return self.observation(seed)
        with self.assertRaises(RuntimeError):
            self.evaluate(stop)
        self.assertFalse((self.out / "complete.json").exists())
        rows = self.evaluate()
        self.assertEqual(self.calls, [9, 3])
        self.assertEqual(rows, self.evaluate())
        self.assertEqual(self.calls, [9, 3])

    def test_drift_inside_block(self):
        def change(seed):
            self.source.write_text("altered")
            return self.observation(seed)
        with self.assertRaises(ValueError):
            self.evaluate(change)
        self.source.write_text("original")
        self.assertEqual([r["data"] for r in self.evaluate()], ["original", "original"])

    def test_changed_design(self):
        self.evaluate()
        self.design["channel"] = "optical"
        with self.assertRaises(ValueError):
            self.evaluate()

    def test_seed_alias(self):
        with self.assertRaises(ValueError):
            self.evaluate(seeds=(42, 42))
        self.evaluate()
        (self.out / "seed-9.json").write_bytes((self.out / "seed-3.json").read_bytes())
        with self.assertRaises(ValueError):
            self.evaluate()

    def test_tampering(self):
        self.evaluate()
        path = self.out / "seed-3.json"
        row = json.loads(path.read_text())
        row["body"]["result"]["seed"] = 100
        path.write_text(json.dumps(row))
        with self.assertRaises(ValueError):
            self.evaluate()

    def test_missing_completed(self):
        self.evaluate()
        (self.out / "seed-3.json").unlink()
        with self.assertRaises(ValueError):
            self.evaluate()

    def test_samples(self):
        self.assertEqual(uniform(5, "a", 19), uniform(5, "a", 19))
        self.assertNotEqual(uniform(5, "a", 19), uniform(5, "a", "19"))
        self.assertEqual(paired_interval([2] * 5), dict(n=5, mean=2, lower=2, upper=2))
        for data in ([1], [1, float("nan")]):
            with self.assertRaises(ValueError):
                paired_interval(data)
