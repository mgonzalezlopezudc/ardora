# SPDX-License-Identifier: LGPL-3.0-or-later
"""Replay orbital passes and challenge the geometry, accounting and controls."""
from copy import deepcopy
import gzip
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from pass_analysis import ROOT, analyze, campaign, read, score

REF = ROOT / 'audit/coexistence/passes'


class OrbitalPassTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        cls.folder = Path(cls.work.name)
        cls.trace = cls.folder / 'trace.events'
        cls.trace.write_bytes(gzip.decompress((REF / 'trace.events.gz').read_bytes()))
        cls.cases = campaign()
        cls.trials = read(cls.trace, len(cls.cases))

    def test_reference(self):
        analyze(self.trace, self.folder)
        for name in ('geometry.csv', 'passes.csv', 'heldout.csv'):
            self.assertEqual((REF / name).read_bytes(), (self.folder / name).read_bytes())

    def test_no_burst(self):
        for n in range(8, 14):
            row = score(n, self.cases[n], self.trials[n])
            self.assertEqual((row['no_burst'], row['confirmed'], row['data_rf_j']), (6, 0, 0))

    def test_invalid_evidence(self):
        for field in ('position', 'air', 'exposure', 'offer', 'outcome', 'delivery', 'rx'):
            with self.subTest(field=field):
                trial = deepcopy(self.trials[15])
                trial[field].append(trial[field][0])
                with self.assertRaises(ValueError):
                    score(15, self.cases[15], trial)

    def test_arrival(self):
        trial = deepcopy(self.trials[15])
        row = trial['air'][0]
        trial['air'][0] = row[:5] + ('127',) + row[6:]
        with self.assertRaisesRegex(ValueError, 'propagation'):
            score(15, self.cases[15], trial)
