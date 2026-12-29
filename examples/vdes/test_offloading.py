# SPDX-License-Identifier: LGPL-3.0-or-later
import unittest

from offloading import observe


class ShoreLog(unittest.TestCase):
    def setUp(self):
        self.lines = [
            "Preparing for running configuration CongestedHarbor, run #0...",
            "[132.5|VdesHarbor.shore.aisApp] Received Message 8 from 244001012 on 161975000 Hz, DAC 0, FI 1, data 484152424f52",
            "End.",
        ]

    def test_sender_clock_and_destination(self):
        self.lines.insert(1, self.lines[1].replace("shore", "ship[0]"))
        delays = observe(self.lines, "CongestedHarbor", 0)
        self.assertEqual(list(delays), [244001012])
        self.assertAlmostEqual(delays[244001012], 0.225)

    def test_unusable_log(self):
        header, receipt, end = self.lines
        for bad in [receipt.replace("132.5", "132.1"), receipt.replace("4841", "4840"),
                    receipt.replace("aisApp", "asmApp"), receipt.replace("012", "013")]:
            with self.assertRaises(ValueError):
                observe([header, bad, end], "CongestedHarbor", 0)
        for lines in [[header, receipt, receipt, end], [header, receipt]]:
            with self.assertRaises(ValueError):
                observe(lines, "CongestedHarbor", 0)
