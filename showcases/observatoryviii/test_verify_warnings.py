# SPDX-License-Identifier: LGPL-3.0-or-later
"""Synthetic controls for the independent Observatory VIII warning replay."""

from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from verify_warnings import verify


class WarningVerificationTest(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name) / "899-normal-clear"
        self.folder.mkdir()
        (self.folder / "events.csv").write_text("day,slot,sector\n0,6,0\n")

    def write_evidence(self, readings):
        header = "endpoint,minute,site,tick,route,traffic\n"
        (self.folder / "high.csv").write_text(header + readings)

    def write_alarms(self, alarms):
        header = "seed,field,mode,point,rule,minute,sector,reason,members,triggerRoute,result,event\n"
        (self.folder / "alarms.csv").write_text(header + alarms)

    def test_exact_persistent_age_and_alarm_mutation(self):
        self.write_evidence(
            "shore,125,18,6,1,1\nshore,125,19,6,1,1\n"
            "shore,145,18,7,1,1\nshore,146,18,6,2,1\n"
            "shore,160,19,7,3,1\n"
        )
        alarm = "899,normal,clear,shore,adaptive,160,0,persistent,19@7 18@7,3,hit,0\n"
        self.write_alarms(alarm)
        self.assertEqual(verify(self.folder, 1),
                         {"local": ({}, 0), "gateway": ({}, 0), "shore": ({0: 40}, 0)})
        for mutated in (alarm.replace("19@7 18@7", "18@7 19@7"),
                        alarm.replace(",3,hit,0", ",1,hit,0"),
                        alarm.replace(",hit,0", ",outside,"),
                        alarm + alarm,
                        ""):
            with self.subTest(mutated=mutated):
                self.write_alarms(mutated)
                with self.assertRaisesRegex(ValueError, "alarms.csv"):
                    verify(self.folder, 1)

    def test_expired_preceding_slot_and_row_boundary(self):
        self.write_evidence(
            "shore,125,18,6,1,1\nshore,125,19,6,1,1\n"
            "shore,145,18,7,1,1\nshore,161,19,7,3,1\n"
            "shore,165,7,8,1,1\nshore,165,8,8,1,1\nshore,165,0,8,1,1\n"
        )
        self.assertEqual(verify(self.folder, 1)["shore"], ({}, 0))

    def test_cooldown_and_moving_patch(self):
        self.write_evidence(
            "shore,165,13,8,1,1\nshore,165,14,8,1,1\n"
            "shore,165,15,8,1,1\nshore,165,22,8,2,1\n"
            "shore,284,19,14,1,1\nshore,284,20,14,1,1\nshore,284,27,14,1,1\n"
            "shore,285,28,14,1,1\n"
        )
        self.write_alarms(
            "899,normal,clear,shore,adaptive,165,0,triple,22@8 13@8 14@8,2,hit,0\n"
            "899,normal,clear,shore,adaptive,285,0,triple,28@14 19@14 20@14,1,outside,\n"
        )
        self.assertEqual(verify(self.folder, 1)["shore"], ({0: 45}, 1))


if __name__ == "__main__":
    unittest.main()
