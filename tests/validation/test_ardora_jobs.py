"""Check worker selection independently of the test host's CPU layout."""

import argparse
from contextlib import redirect_stderr
from io import StringIO
import os
from pathlib import Path
import runpy
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import ardora_jobs


class WorkersTest(unittest.TestCase):
    def test_affinity_counts_physical_cores_across_sockets(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for cpu, (package, core) in enumerate([(0, 0), (0, 1), (0, 0), (1, 0)]):
                path = root / f"cpu{cpu}/topology"
                path.mkdir(parents=True)
                (path / "physical_package_id").write_text(str(package))
                (path / "core_id").write_text(str(core))
            self.assertEqual(ardora_jobs.physical_cores({0, 2}, root), 1)
            self.assertEqual(ardora_jobs.physical_cores({0, 2, 3}, root), 2)
            self.assertEqual(ardora_jobs.physical_cores(range(4), root), 3)

    def test_host_and_inherited_cgroup_limits(self):
        with tempfile.TemporaryDirectory() as directory:
            proc = Path(directory) / "proc"
            group = Path(directory) / "cgroup"
            (proc / "self").mkdir(parents=True)
            (proc / "meminfo").write_text("MemAvailable: 8388608 kB\n")
            (proc / "self/cgroup").write_text("0::/parent/worker\n")
            child = group / "parent/worker"
            child.mkdir(parents=True)
            (group / "cpu.max").write_text("max 100000")
            (child.parent / "cpu.max").write_text("250000 100000")
            (child / "memory.max").write_text(str(4 * 1024 ** 3))
            (child / "memory.current").write_text(str(1024 ** 3))
            self.assertCountEqual([v for _, v in ardora_jobs.resource_limits(proc, group)], [8, 2, 3])
            (proc / "self/cgroup").write_text("0::/\n")
            (group / "cpu.max").write_text("50000 100000")
            self.assertCountEqual([v for _, v in ardora_jobs.resource_limits(proc, group)], [8, 0])

    def test_credit_only_clean_inactive_file_cache(self):
        gib = 1024 ** 3
        with tempfile.TemporaryDirectory() as directory:
            group = Path(directory)
            (group / "memory.max").write_text(str(8 * gib))
            (group / "memory.current").write_text(str(6 * gib + gib // 4))
            stats = group / "memory.stat"

            def budget():
                return [value for _, value in ardora_jobs.resource_limits(group, group)]

            self.assertEqual(budget(), [1])
            clean = f"inactive_file {3*gib}\nfile {4*gib}\nshmem 0\nfile_dirty 0\nfile_writeback 0\nfile_mapped 0\n"
            stats.write_text(clean)
            self.assertEqual(budget(), [4])
            for counter in ("file_dirty", "file_writeback", "file_mapped"):
                stats.write_text(clean.replace(f"{counter} 0", f"{counter} {2*gib}"))
                self.assertEqual(budget(), [2])
            stats.write_text(clean.replace("shmem 0", f"shmem {4*gib}"))
            self.assertEqual(budget(), [1])
            for incomplete in ("inactive_file 5000000000", clean.replace("file_dirty 0", "file_dirty invalid")):
                stats.write_text(incomplete)
                self.assertEqual(budget(), [1])

    def test_diagnostics_are_opt_in(self):
        with patch.dict(os.environ, {}, clear=True), patch.object(os, "sched_getaffinity", create=True,
                                                                 return_value={0}), \
                patch.object(ardora_jobs, "physical_cores", return_value=4), \
                patch.object(ardora_jobs, "resource_limits", return_value=[("host memory", 2)]):
            with redirect_stderr(StringIO()) as err:
                self.assertEqual(ardora_jobs.automatic_jobs(), 2)
                self.assertEqual(err.getvalue(), "")
                os.environ["ARDORA_JOBS_VERBOSE"] = "1"
                self.assertEqual(ardora_jobs.automatic_jobs(), 2)
                self.assertIn("jobs=2 (physical cores=4, host memory=2)", err.getvalue())

    def test_fallback_and_lower_bound(self):
        with patch.object(os, "sched_getaffinity", create=True, return_value={0}):
            with patch.object(ardora_jobs, "physical_cores", side_effect=OSError):
                self.assertEqual(ardora_jobs.automatic_jobs(), 1)
            with patch.object(ardora_jobs, "physical_cores", return_value=4):
                for limits, expected in [([], 4), ([8, 3], 3), ([-1, 2], 1), ([0], 1)]:
                    with patch.object(ardora_jobs, "resource_limits", return_value=list(enumerate(limits))):
                        self.assertEqual(ardora_jobs.automatic_jobs(), expected)

    def test_command_overrides_environment_before_detection(self):
        with patch.dict(os.environ, {}, clear=True), patch.object(ardora_jobs, "automatic_jobs", return_value=8) as auto:
            def parse(*options):
                parser = argparse.ArgumentParser()
                ardora_jobs.add_jobs(parser)
                return parser.parse_args(options).jobs

            os.environ["ARDORA_JOBS"] = "bad"
            self.assertEqual(parse("--jobs", "1"), 1)
            os.environ["ARDORA_JOBS"] = "3"
            self.assertEqual(parse(), 3)
            auto.assert_not_called()
            self.assertEqual(parse("--jobs", "auto"), 8)
            del os.environ["ARDORA_JOBS"]
            self.assertEqual(parse(), 8)
            for value in ("0", "-1", "", "many"):
                os.environ["ARDORA_JOBS"] = value
                with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
                    parse()
                self.assertEqual(error.exception.code, 2)

    def test_private_build_limits(self):
        with patch.dict(os.environ, {"ARDORA_JOBS": "1"}, clear=True), patch.object(
                ardora_jobs, "automatic_jobs", return_value=4):
            self.assertEqual(ardora_jobs.make_options(), ["-j4"])
            for flags in ("w -j2", "--jobs=2", "-j --jobserver-auth=3,4", "--jobserver-auth=fifo:/tmp/jobs"):
                os.environ["MAKEFLAGS"] = flags
                self.assertEqual(ardora_jobs.make_options(), [])
            os.environ["ARDORA_BUILD_JOBS"] = "2"
            self.assertEqual(ardora_jobs.make_options(), ["-j2"])
            os.environ["ARDORA_BUILD_JOBS"] = "auto"
            self.assertEqual(ardora_jobs.make_options(), ["-j4"])
            for value in ("0", "-1", "", "many"):
                os.environ["ARDORA_BUILD_JOBS"] = value
                with self.assertRaisesRegex(SystemExit, "ARDORA_BUILD_JOBS"):
                    ardora_jobs.make_options()

    def test_calibration_sets_openblas_only_for_command_before_numpy(self):
        script = Path(__file__).resolve().parents[1] / "protocol/ais/generate_gmsk_reference.py"
        # Stop exactly at the first NumPy import, even on hosts without SciPy.
        for name, initial, expected in (("__main__", {}, "1"), ("__main__", {"OPENBLAS_NUM_THREADS": "2"}, "2"),
                                        ("library", {}, None)):
            with patch.dict(os.environ, initial, clear=True), patch.dict(sys.modules, {"numpy": None}):
                with self.assertRaises(ModuleNotFoundError) as error:
                    runpy.run_path(str(script), run_name=name)
                self.assertEqual(error.exception.name, "numpy")
                self.assertEqual(os.environ.get("OPENBLAS_NUM_THREADS"), expected)

    def test_observatory_mac_uses_the_shared_limit(self):
        script = Path(__file__).resolve().parents[2] / "showcases/observatoryviii/mac/benchmark_current.py"
        with patch.object(sys, "path", sys.path.copy()):
            prepare = runpy.run_path(str(script))["prepare_run"]
        with tempfile.TemporaryDirectory() as directory, patch.dict(os.environ, ARDORA_JOBS="6"):
            output = ["--output", directory]
            self.assertEqual(prepare(output).jobs, 6)
            self.assertEqual(prepare([*output, "--jobs", "7"]).jobs, 7)
            with patch.object(ardora_jobs, "automatic_jobs", return_value=8):
                self.assertEqual(prepare([*output, "--jobs", "auto"]).jobs, 8)
            for args in (["--jobs", "0"], ["--seeds", "0"], ["--counts", "7"]):
                with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
                    prepare([*output, *args])
                self.assertEqual(error.exception.code, 2)
            previous = Path(directory) / "results.csv"
            previous.write_text("previous results")
            with redirect_stderr(StringIO()) as message, self.assertRaises(SystemExit):
                prepare(output)
            self.assertIn("output must be empty", message.getvalue())
            self.assertEqual(previous.read_text(), "previous results")
