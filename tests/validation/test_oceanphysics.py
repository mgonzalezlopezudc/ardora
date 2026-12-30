# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise replay scheduling and failure reporting without a simulator."""
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch


CHECK = Path(__file__).resolve().parents[2] / "showcases/oceanphysics/check.py"


class ReplaySchedulingTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.output = Path(temp.name) / "results"
        self.command = [str(CHECK), "--mode", "release", "--output", str(self.output)]

    def test_invalid_budget_stops_before_calibration(self):
        for jobs in ("0", "-1"):
            result = subprocess.run([sys.executable, *self.command, "--jobs", jobs], text=True, capture_output=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("jobs must be positive", result.stderr)
            self.assertFalse(self.output.exists())

    def test_parallel_failure_keeps_separate_logs_and_no_summary(self):
        first_pair = threading.Barrier(2, timeout=5)

        def simulate(args, **kwargs):
            if args[0] == sys.executable:
                fit = Path(args[2])
                fit.mkdir()
                (fit / "waveform-per.csv").write_text("snir_db,per\n")
                (fit / "waveform-profile.txt").write_text("centerFrequencyHz=11520\n")
                return subprocess.CompletedProcess(args, 0)
            config = args[args.index("-c") + 1]
            directory = Path(next(arg.split("=", 1)[1] for arg in args if arg.startswith("--result-dir=")))
            if directory.name in ("Red", "RedCompensated"):
                first_pair.wait()
            return subprocess.CompletedProcess(args, 1, stdout=f"failed {config}")

        with patch.object(sys, "argv", [*self.command, "--jobs", "2"]), patch("subprocess.run", simulate):
            with self.assertRaisesRegex(ValueError, "Red simulator failed"):
                runpy.run_path(str(CHECK), run_name="__main__")
        for name in ("Red", "RedCompensated"):
            self.assertEqual((self.output / name / "run.log").read_text(), f"failed {name}")
        self.assertFalse((self.output / "results.json").exists())
