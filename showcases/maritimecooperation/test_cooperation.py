# SPDX-License-Identifier: LGPL-3.0-or-later
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from check_cooperation import Trajectory, check_samples, read


class VectorReaderTest(unittest.TestCase):
    def test_nonfinite_trajectory_samples(self):
        paths = [Trajectory((x, 0), 1, [], 0) for x in (0, 1)]
        data = {("probe", name + ":vector"): [(0, value)] for name, value in
                (("firstX", 0), ("firstY", 0), ("secondX", 1), ("secondY", 0), ("separation", 1))}
        self.assertEqual(check_samples(data, paths, 0), 1)
        for key in data:
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "mismatch"):
                check_samples(data | {key: [(0, float("nan"))]}, paths, 0)

    def test_shared_ticks_preserve_nanoseconds_and_record_order(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "samples.vec"
            path.write_text("vector 1 net.probe first:vector ETV\n"
                            "vector 2 net.ship.mobility speed:vector ETV\n"
                            "1 5 1.000000007 3\n2 5 1.000000007 4\n"
                            "1 6 1.000000007 5\n2 7 1.0000000089 6\n")
            self.assertEqual(read(path.parent), {
                ("probe", "first:vector"): [(1000000007, 3.), (1000000007, 5.)],
                ("ship.mobility", "speed:vector"): [(1000000007, 4.), (1000000008, 6.)],
            })
