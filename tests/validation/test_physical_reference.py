# SPDX-License-Identifier: LGPL-3.0-or-later
import math
import random
import unittest

from acoustic.check_physical_reference import scalar_errors, trial_errors


class GaussianReferenceTest(unittest.TestCase):
    def test_draw_order_across_batches(self):
        for db, trials, seed in [(4, 0, 1), (6, 511, 171), (4, 512, 0), (5, 513, -7), (7, 1031, 2**64)]:
            with self.subTest(db=db, trials=trials, seed=seed):
                sigma = math.sqrt(1 / (2 * 10**(db/10)))
                self.assertEqual(trial_errors(db, trials, seed), scalar_errors(sigma, trials, random.Random(seed)))
