"""Protect the deployment split and distinguish overlapping interference from energy."""
from copy import deepcopy
from pathlib import Path
import tempfile
import unittest

import analyze
from compare_placement import choose, load, reference_number, summarize
from footprint import peak
from placement import ROOT, fixture

EVIDENCE = ROOT / "audit/coexistence/placement"


class PlacementTest(unittest.TestCase):
    def test_second_receiver_uses_same_profile_and_seed(self):
        indices = [reference_number(i, True) for i in range(288)]
        self.assertEqual(indices, [n for n in range(576) if n % 16 >= 8])
        text = fixture(1.5625, True)
        self.assertIn('== 1 ? "^.^.vessel[4].terRadio.receiver[3]"', text)
        self.assertIn('satMac.transmitPower = 1.5625W', text)
        self.assertIn('total 288, successful 288', text)

    def test_holdout_cannot_change_selection(self):
        arms = {(3.125, "fixed"): [dict(seed=811, missing=1, delay_s=30), dict(seed=817, missing=0, delay_s=20)],
                (1.5625, "exclusive"): [dict(seed=811, missing=0, delay_s=47)]}
        self.assertEqual(choose(arms, 0), (1.5625, "exclusive"))
        self.assertEqual(choose(arms, 1), (3.125, "fixed"))
        arms[3.125, "fixed"][1].update(missing=48, delay_s=60)
        self.assertEqual(choose(arms, 1), (3.125, "fixed"))

    def test_peak_sums_only_simultaneous_signals(self):
        self.assertEqual(peak(1, 2, [(0, 1, 3), (2, 3, 5)]), 0)
        self.assertEqual(peak(1, 2, [(0, 1.5, 3), (1.5, 3, 5)]), 5)
        self.assertEqual(peak(1, 2, [(0, 1.6, 3), (1.5, 3, 5)]), 8)

    def test_recorded_comparisons(self):
        rows = load(EVIDENCE / "passes.csv")
        with tempfile.TemporaryDirectory() as work:
            for filename, records in zip(("choices.csv", "summary.csv"), summarize(rows), strict=True):
                output = Path(work) / filename
                analyze.write_trials(records, output)
                self.assertEqual(output.read_bytes(), (EVIDENCE / filename).read_bytes())
        broken = deepcopy(rows)
        broken[0] = broken[1]
        with self.assertRaisesRegex(ValueError, "Unpaired"):
            summarize(broken)
