# SPDX-License-Identifier: LGPL-3.0-or-later
import math
import unittest

from cooperative import locate, relay


class CooperativeTest(unittest.TestCase):
    def test_geometry(self):
        rows = [(.01 + .25*i + .1832 + math.hypot(10*i-4, 140)/1500, i+1, 0, 12)
                for i in range(3)]
        x, z = locate(rows, True)
        self.assertAlmostEqual(x, 4)
        self.assertAlmostEqual(z, -10)
        self.assertIsNone(locate(rows, False))
        self.assertIsNone(locate(rows[1:], True))
        for index, timestamp in [(1, rows[1][0]+.001), (1, math.nan), (0, .1932 - (rows[0][0]-.1932))]:
            damaged = rows.copy()
            damaged[index] = (timestamp, index+1, 0, 12)
            self.assertIsNone(locate(damaged, True))

    def test_two_rounds_and_expiration(self):
        rows = [(.8, 3, 0, 12)]
        self.assertEqual(relay(rows, False)["covered"], 0)
        self.assertEqual(relay(rows, True)["covered"], 3)
        self.assertIsNone(relay([], True)["rmseC"])
