"""Small receiver comparisons with both failures and missing observations."""
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import unittest

from compare import compare


class TestFieldComparison(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name) / "data"
        shutil.copytree(Path(__file__).with_name("synthetic"), self.folder)

    def test_denominators(self):
        report = compare(self.folder)
        observed, missing = report["groups"]
        self.assertEqual(observed["stratum"], "open")
        self.assertEqual((observed["opportunities"], observed["model_only"], observed["measurement_only"],
                          observed["paired"], observed["power_pairs"]), (6, 1, 1, 4, 2))
        for field in ("model_false_positive", "model_false_negative", "both_decoded", "both_failed"):
            self.assertEqual(observed[field], 1)
        for field in ("paired_model_per", "paired_measured_per", "paired_disagreement"):
            self.assertEqual(observed[field], .5)
        self.assertEqual(observed["power_bias_db"], -1)
        self.assertEqual(observed["power_mae_db"], 3)
        self.assertAlmostEqual(observed["power_rmse_db"], 10 ** .5)
        self.assertEqual((missing["neither"], missing["paired"]), (1, 0))
        for field in ("paired_model_per", "paired_measured_per", "paired_disagreement", "power_bias_db"):
            self.assertIsNone(missing[field])
        self.assertEqual(report["campaign"]["kind"], "synthetic")
        self.assertEqual(report["inputs_sha256"]["measurements.csv"],
                         hashlib.sha256((self.folder / "measurements.csv").read_bytes()).hexdigest())

    def test_no_model_failures(self):
        path = self.folder / "model.csv"
        path.write_text(path.read_text().replace(",17,0,", ",17,1,"))
        group = compare(self.folder)["groups"][0]
        self.assertEqual((group["paired_model_per"], group["paired_measured_per"]), (0, .5))
        self.assertEqual((group["model_false_positive"], group["model_false_negative"]), (2, 0))

    def test_separate_receivers(self):
        path = self.folder / "opportunities.csv"
        first = path.read_text().splitlines()[1]
        path.write_text(path.read_text() + first.replace("ship", "shore") + "\n")
        groups = compare(self.folder)["groups"]
        self.assertEqual(len(groups), 3)
        self.assertEqual(next(row["neither"] for row in groups if row["receiver"] == "shore"), 1)

    def test_clock_boundary(self):
        path = self.folder / "measurements.csv"
        text = path.read_text()
        path.write_text(text.replace(".001Z", ".002Z"))
        self.assertEqual(compare(self.folder)["groups"][0]["paired"], 4)
        path.write_text(text.replace(".001Z", ".002001Z"))
        with self.assertRaisesRegex(ValueError, "timestamp outside tolerance"):
            compare(self.folder)

    def test_invalid_inputs(self):
        path = self.folder / "measurements.csv"
        text = path.read_text()
        for malformed in (text + text.splitlines()[1] + "\n", text.replace("-99", "NaN"),
                          text.replace(",17,", ",19,"), text.replace("ship", "wrong"),
                          text.replace(",0,-99", ",,-99"), text.replace("Z,", ",")):
            with self.subTest(malformed=malformed):
                path.write_text(malformed)
                with self.assertRaises(ValueError):
                    compare(self.folder)

    def test_manifest(self):
        path = self.folder / "campaign.json"
        campaign = json.loads(path.read_text())
        del campaign["power_reference"]
        path.write_text(json.dumps(campaign))
        with self.assertRaisesRegex(ValueError, "campaign descriptions"):
            compare(self.folder)


if __name__ == "__main__":
    unittest.main()
