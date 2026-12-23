# SPDX-License-Identifier: LGPL-3.0-or-later
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from check_cooperation import read


class VectorReaderTest(unittest.TestCase):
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
