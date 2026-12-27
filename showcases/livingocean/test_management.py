# SPDX-License-Identifier: LGPL-3.0-or-later
"""Literal RFC 7252 requests and independent OC v1 bytes. MODE enables the acoustic test."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from management import commands, translate

# Version 1, CON, two-byte token. IDs wrap but the OC command sequence must increase.
READ = bytes.fromhex("42 01 fffe aabb b6 737461747573")
SET = bytes.fromhex("42 03 ffff 0011 bb 696e74657276616c2d6d73 10 ff 32303030")
FORBIDDEN = bytes.fromhex("42 03 0000 0022 b6 737461747573 10 ff 31")
AGAIN = bytes.fromhex("40 01 0001 b6 737461747573")
TRACE = [READ, SET, SET, FORBIDDEN, READ, AGAIN]


class Management(unittest.TestCase):
    def test_packets(self):
        self.assertEqual(translate(TRACE), [
            bytes.fromhex("4f430101 00000001 00000000"),
            bytes.fromhex("4f430102 00000002 000007d0"),
            bytes.fromhex("4f430108 00000003 00000001"),
            bytes.fromhex("4f430101 00000004 00000000")])
        self.assertEqual(commands(TRACE), "1 1 0  2 2 2000  8 3 1  1 4 0")

    def test_bounds(self):
        self.assertEqual(commands([SET[:-4] + b"3600000"]), "2 1 3600000")
        for fmt in (b"\x10", b"\x11\0", b"\x12\0\0"):
            self.assertEqual(commands([SET[:-6] + fmt + b"\xff1"]), "2 1 1")
        self.assertEqual(commands([b"\x48" + AGAIN[1:4] + b"12345678" + AGAIN[4:]]), "1 1 0")

    def test_rejections(self):
        for trace in ([], [SET, SET[:-1] + b"1"], [SET, SET[:4] + b"xx" + SET[6:]]):
            with self.assertRaises(ValueError):
                translate(trace)
        for data in (READ[:-1], bytes.fromhex("40010001bb737461747573"), READ + b"\xff1", READ + b"\x00", b"\x49" + READ[1:],
                     b"\x52" + READ[1:], b"\x82" + READ[1:], b"\x42\x02" + READ[2:],
                     SET[:-6] + b"\x11\x32\xff1", SET[:-6] + b"\xff1", SET[:-5] + b"1",
                     SET[:-4] + b"0", SET[:-4] + b"3600001", SET[:-4] + b"+1",
                     SET[:-4] + b"00000001", SET[:-4] + b"2\xff", SET[:-4]):
            with self.subTest(data=data), self.assertRaises(ValueError):
                translate([data])

    @unittest.skipUnless(os.getenv("MODE") in ("debug", "release"), "set MODE for native replay")
    def test_acoustic(self):
        from check import load
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            with (out / "run.log").open("w") as log:
                subprocess.run(["ardora", "--" + os.environ["MODE"], "-u", "Cmdenv", "-c", "Control",
                                "-r", "0", f"--result-dir={out}", f'--*.buoy.app[1].commands="{commands(TRACE)}"'],
                               cwd=Path(__file__).parent, check=True, stdout=log)
            scalars, vectors, _ = load(out)
            for name, expected in (("transaction", [1, 2, 3, 4]), ("replyOperation", [4, 5, 6, 4]),
                                   ("intervalMs", [5000, 2000, 0, 2000])):
                self.assertEqual([x for _, x in vectors["buoy.app[1]", name]], expected)
            self.assertEqual(scalars["sensor[0].app[0]", "intervalChanges"], 1)
            self.assertEqual([t for t, _ in vectors["sensor[0].app[0]", "measurement"]],
                             [0, 5, 10, 12, 14, 16, 18, 20])


if __name__ == "__main__":
    unittest.main()
