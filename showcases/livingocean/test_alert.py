# SPDX-License-Identifier: LGPL-3.0-or-later
"""An acoustic arrival can fall between wire timestamp ticks."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from check import HERE, RECORD, load


@unittest.skipUnless(os.getenv("MODE") in ("debug", "release"), "requires a simulation build")
class AlertTiming(unittest.TestCase):
    def test_fractional_arrival(self):
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            with (out / "run.log").open("w") as log:
                subprocess.run(["ardora", "--" + os.environ["MODE"], "-u", "Cmdenv", "-c", "Alert",
                                "-r", "0", "--simtime-resolution=ps", f"--result-dir={out}"],
                               cwd=HERE, check=True, stdout=log, stderr=subprocess.STDOUT)
            _, vectors, events = load(out)
            # Sender starts at 11.01 s. Add 160 ms airtime, 10/1500 s propagation and 1 s delay.
            times = [0, 5, 10, 12.176666667, 15, 20, 25, 30, 35, 40]
            self.assertEqual([t for t, _ in vectors["sensor[1].app[0]", "measurement"]], times)
            extra = RECORD.pack(1, 2, 3, 12176666667, 18, 1, 1, 3, 12)
            self.assertIn(extra, events["received"])
