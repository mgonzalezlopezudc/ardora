"""Offline controls for the optional INFORE comparison."""

from pathlib import Path
import tempfile
import unittest

from ais_cadence import field_groups, motion, read_archive, simulated_gaps, summarize
from maritime import Results


def report(second, ship="a", kind="60", speed="6", course="359"):
    return dict(shipid=ship, t=f"2020-03-01T00:00:{second:02d}Z", shiptype=kind, speed=speed, course=course)


class FieldTest(unittest.TestCase):
    def test_pinned_input(self):
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            read_archive(Path(__file__))

    def test_screen(self):
        for speed, nominal in [(6, 10), (12, 10), (16, 6), (21, 6), (25, 2), (35, 2)]:
            self.assertEqual(motion(report(0, speed=str(speed), kind="89"))[0], nominal)
        for speed in ("", "5.9", "14", "23", "35.1"):
            self.assertIsNone(motion(report(0, speed=speed)))
        for kind in ("", "59", "90"):
            self.assertIsNone(motion(report(0, kind=kind)))

    def test_adjacency_before_screening(self):
        counts, groups = field_groups([report(20), report(0), report(10, course=""),
                                       report(5, ship="b"), report(25, ship="b"),
                                       report(21, kind="70"), report(22, course="360"), report(24)])
        self.assertEqual(counts, {"ships": 2, "rows": 8})
        self.assertEqual(dict(groups), {10: [[20]]})

    def test_ties_wrap_and_inclusive_limits(self):
        _, groups = field_groups([report(0), report(0, course="2", speed="7"),
                                  report(10, course="5.1", speed="7"),
                                  report(20, course="5", speed="8.1"), report(50, course="4", speed="8")])
        self.assertEqual(groups[10], [[0, 30]])

    def test_weight_per_ship_and_long_gap_boundary(self):
        stats = summarize([[10] * 100, [9, 11] + [15, 16] * 4, [0] * 9], 10)
        self.assertEqual((stats["eligible_intervals"], stats["intervals"], stats["series"]), (119, 110, 2))
        self.assertEqual(stats["median_s"], 12.5)
        self.assertEqual(stats["within_one_s"], .6)
        self.assertEqual(stats["long_gap"], .2)
        self.assertEqual(stats["long_intervals"], 4)
        with self.assertRaises(ValueError):
            summarize([[10] * 9], 10)


class SimulationTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        folder = Path(directory.name)
        export = folder / "results.csv"
        export.write_text("""run,type,module,name,attrname,attrvalue,value
run1,runattr,,,configname,ShoreCadence,
run1,runattr,,,runnumber,0,
run1,runattr,,,seedset,0,
run1,scalar,net.ship[0].radio.transmitter,rfTransmissions:count,,,62
""")
        self.results = Results(export, "ShoreCadence", 0)
        self.path = folder / "observations.csv"
        records = ["RUN,1,run1,-3,0,ship[*],shore,1,0,ship[*]",
                   "STATION,1,net.ship[0],42,classA,1,0", "STATION,2,net.shore,43,shore,0,1"]
        times = [119999, 120900, *range(130000, 720001, 10000)]
        for index, end in enumerate(times):
            records.extend([f"ADMISSION,1,42,1,161975000,{end-25}",
                            f"TX,{index},1,1,161975000,{end-25},{end-1}",
                            f"RX,{index},2,2,{end-24},{end},1,0.001",
                            f"DELIVERY,2,42,1,161975000,{end-24},{end},{end},0,0,97,901"])
        self.path.write_text("\n".join(records) + "\nCOMPLETE,721000\n")

    def test_truncate_each_timestamp_and_exclude_end(self):
        self.assertEqual(simulated_gaps(self.results, 5, 10), [10] * 59)

    def test_wrong_speed_or_cadence(self):
        with self.assertRaisesRegex(ValueError, "motion"):
            simulated_gaps(self.results, 10, 6)
        with self.assertRaisesRegex(ValueError, "cadence"):
            simulated_gaps(self.results, 5, 11)

    def test_mismatched_run_or_incomplete_window(self):
        original = self.path.read_text()
        for old, new in [("run1", "run2"), ("721000", "720000")]:
            self.path.write_text(original.replace(old, new))
            with self.assertRaisesRegex(ValueError, "window"):
                simulated_gaps(self.results, 5, 10)
