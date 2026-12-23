import copy
import hashlib
import json
import lzma
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import benchmark_scripts as bench


class BenchmarkTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.recording = self.root / "recording.csv"
        self.recording.write_text("original")
        self.case = bench.Workload("demo", "script.py", (), (self.recording,), (self.recording,))

    def test_recorded_ais_observations(self):
        data = lzma.decompress((bench.HERE / "data/CompareLowLoad-0.csv.xz").read_bytes())
        self.assertEqual(hashlib.sha256(data).hexdigest(),
                         "aca286ec7ba1c02ecac86e4c57be8677eac3ddd750196bf403de09cf98e584cc")
        self.recording.write_bytes(data)
        summary = subprocess.check_output([sys.executable, bench.ROOT / bench.AIS, "--overlap", self.recording],
                                          text=True)
        self.assertIn("1841 transmissions from 60 to 239 s", summary)
        self.assertIn("AisTrafficDensity.shore: 426/1812 position reports", summary)
        self.assertIn("Same-channel overlap: 1451/1812 position reports (65 delivered)", summary)
        self.assertIn("AisTrafficDensity.ship[100]: 515/1800 position reports", summary)

    def test_exclude_warmup_and_take_each_median(self):
        samples = [dict(cpu_s=cpu, elapsed_s=wall, peak_rss_kib=rss)
                   for cpu, wall, rss in [(99, 99, 99), (1, 5, 6), (7, 9, 2), (3, 4, 8)]]
        with patch.object(bench, "measure", side_effect=[("same", row) for row in samples]):
            report = bench.benchmark(self.case, 3)
        self.assertEqual(report["samples"], samples[1:])
        self.assertEqual(report["median"], dict(cpu_s=3, elapsed_s=5, peak_rss_kib=6))

    def test_fail_if_output_or_recording_changes(self):
        with patch.object(bench, "measure", side_effect=[("same", {}), ("changed", {})]):
            with self.assertRaisesRegex(ValueError, "inconsistent checker output"):
                bench.benchmark(self.case, 1)

        def mutate(case):
            self.recording.write_text("changed")
            return "same", {}

        with patch.object(bench, "measure", side_effect=mutate):
            with self.assertRaisesRegex(ValueError, "input changed"):
                bench.benchmark(self.case, 1)

    def test_compare_like_for_like(self):
        row = dict(input_sha256="input", stdout_sha256="output", median=dict(cpu_s=4))
        old = dict(schema=1, revision="old", environment={}, workloads={"demo": row})
        current = copy.deepcopy(old)
        current["workloads"]["demo"]["median"]["cpu_s"] = 3
        bench.compare(current, old)
        self.assertEqual(current["workloads"]["demo"]["change_percent"]["cpu_s"], -25)
        for key in ("input_sha256", "stdout_sha256", "median"):
            altered = copy.deepcopy(old)
            altered["workloads"]["demo"][key] = {"cpu_s": 0} if key == "median" else "changed"
            with self.subTest(key=key), self.assertRaises(ValueError):
                bench.compare(current, altered)
        with self.assertRaisesRegex(ValueError, "workload selections"):
            bench.compare(current, dict(old, workloads={}))

    def test_incomplete_navigation_suite(self):
        (self.root / "environment.json").write_text(json.dumps({"mode": "release"}))
        (self.root / "studies.json").write_text(json.dumps({"anchor-selection": {"status": "passed"}}))
        with self.assertRaisesRegex(ValueError, "missing study fusion"):
            list(bench.study_workloads(self.root))

    def test_archive_fingerprint_uses_lookup_table(self):
        case = bench.Workload("standards", bench.STANDARDS, (), (), ())
        archive = self.root / "standard/archive.md"
        archive.parent.mkdir()
        table = "| Lookup | PDF | Pages | Clause | Hash |\n|---|---|---|---|---|\n| a | a.pdf | 12 | 2 | abc |\n"
        with patch("check_standards.EVIDENCE", self.root):
            archive.write_text(table)
            original = case.fingerprint()
            archive.write_text("Updated usage instructions\n\n" + table)
            self.assertEqual(original, case.fingerprint())
            archive.write_text(table.replace(" | 2 | ", " | 3 | "))
            self.assertNotEqual(original, case.fingerprint())

    def test_reject_overwriting_baseline_or_input(self):
        for flag in ("--baseline", "--ais"):
            result = subprocess.run([sys.executable, bench.HERE / "benchmark_scripts.py", flag, self.recording,
                                     "--output", self.recording], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertIn("choose an output distinct", result.stderr)
            self.assertEqual(self.recording.read_text(), "original")
