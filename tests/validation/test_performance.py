"""Check which successful CI jobs can be compared."""
from contextlib import redirect_stdout
from copy import deepcopy
from io import StringIO
import json
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "performance.py"


class PerformanceTest(unittest.TestCase):
    def setUp(self):
        timing = dict(inputs="abc", elapsed_seconds=2, cpu_seconds=1, peak_rss_kib=1024)
        mode = dict(build=timing.copy(), validation=timing.copy(), native=timing.copy(), workload="test",
                    framework="hit", compiler=dict(hits=3, calls=4))
        self.current = dict(commit="123", debug=mode, release=deepcopy(mode),
                            scripts={"ais-101": dict(timing, inputs="input", output="output")})
        self.prior = deepcopy(self.current)

    def report(self):
        output = StringIO()
        with redirect_stdout(output):
            runpy.run_path(str(SCRIPT))["report"](self.current, self.prior)
        return output.getvalue()

    def test_compare_only_matching_results(self):
        self.prior["scripts"]["ais-101"]["elapsed_seconds"] = 1
        self.assertIn("+100.0%", self.report())
        self.prior["scripts"]["ais-101"]["output"] = "changed"
        with self.assertRaisesRegex(ValueError, "different output"):
            self.report()
        self.prior["scripts"]["ais-101"]["inputs"] = "new experiment"
        self.assertNotIn("+100.0%", self.report())
        self.prior["debug"]["workload"] = "other"
        self.prior["release"]["native"]["elapsed_seconds"] = 4
        report = self.report()
        for step in ("build", "validation", "native"):
            self.assertIn(f"| debug {step} | 2.000 | — | 1.000 | — | 1.0 | — |", report)
        self.assertIn("| release native | 2.000 | -50.0% |", report)
        self.assertIn("| debug | hit | 3/4 (75.0%) | — |", report)
        self.assertIn("| release | hit | 3/4 (75.0%) | 3/4 (75.0%) |", report)

    def test_incremental_hits_are_part_of_the_total(self):
        self.current["debug"]["compiler"]["incremental_hits"] = 2
        self.assertIn("3/4 (75.0%), including 2 from incremental storage | 3/4 (75.0%)", self.report())

    def test_failed_command_cannot_publish_timings(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "timing.json"
            measure = runpy.run_path(str(SCRIPT))["measure"]
            with self.assertRaises(subprocess.CalledProcessError):
                measure(path, [sys.executable, "-c", "raise SystemExit(7)"])
            self.assertFalse(path.exists())

    def test_sustained_slowdown_requires_distinct_matching_commits(self):
        self.prior["commit"] = "previous"
        self.prior["history"] = [dict(deepcopy(self.current), commit=str(i)) for i in range(3)]
        self.current["scripts"]["ais-101"]["elapsed_seconds"] = 2.4
        self.assertNotIn("Sustained", self.report())
        self.prior["scripts"]["ais-101"]["elapsed_seconds"] = 2.5
        self.assertIn("Sustained slowdown in ais-101", self.report())
        oldest = self.prior["history"][-1]
        oldest["scripts"]["ais-101"]["output"] = "different results"
        self.assertNotIn("Sustained", self.report())
        oldest["scripts"]["ais-101"]["output"] = "output"
        oldest["commit"] = self.current["commit"]
        self.assertNotIn("Sustained", self.report())

    def test_history_is_bounded_flat_and_newest_first(self):
        history = runpy.run_path(str(SCRIPT))["previous_commits"]
        prior = dict(commit="a", history=[dict(commit=str(i)) for i in range(20)])
        self.assertEqual(history(self.current, prior), [dict(commit="a"), *prior["history"][:11]])
        self.assertEqual(history(self.current, {}), [])

    def test_sustained_slowdown_matches_each_mode_independently(self):
        for sample in (self.current, self.prior):
            sample["release"] = deepcopy(sample["release"])
            sample["release"]["native"] = dict(sample["release"]["native"], elapsed_seconds=3)
        self.prior["commit"] = "previous"
        self.prior["history"] = [dict(deepcopy(self.current), commit=str(i)) for i in range(3)]
        for sample in self.prior["history"]:
            sample["release"]["native"]["elapsed_seconds"] = 2
            sample["debug"]["workload"] = "other"
        self.assertIn("Sustained slowdown in release native", self.report())
        self.prior["history"][0]["release"]["workload"] = "different"
        self.assertNotIn("Sustained", self.report())

    def test_setup_alert_requires_matching_cache_states(self):
        self.current["debug"]["setup"] = dict(elapsed_seconds=24, packages="hit", compiler="exact")
        self.prior = dict(deepcopy(self.current), commit="previous")
        self.prior["history"] = [dict(deepcopy(self.current), commit=str(i)) for i in range(3)]
        for sample in self.prior["history"]:
            sample["debug"]["setup"]["elapsed_seconds"] = 20
        alert = "Sustained slowdown in debug setup"
        self.assertIn(alert, self.report())
        oldest = self.prior["history"][-1]["debug"]
        setup = oldest.pop("setup")
        self.assertNotIn(alert, self.report())
        for change in (dict(packages="miss"), dict(packages="fallback"), dict(compiler="fallback"),
                       dict(compiler="miss")):
            with self.subTest(change=change):
                oldest["setup"] = dict(setup, **change)
                self.assertNotIn(alert, self.report())
        oldest["setup"] = setup
        oldest["workload"] = "other"
        self.assertNotIn(alert, self.report())
        self.current["debug"]["setup"]["packages"] = "fallback"
        self.assertIn("debug | 24 | fallback | exact", self.report())

    def test_phase_fingerprints(self):
        fingerprint = runpy.run_path(str(SCRIPT))["fingerprint"]

        def changed(path):
            entry = b"100644 abc 0\t" + path.encode()
            return {phase for phase in ("build", "validation", "native")
                    if fingerprint(phase, [], ["cmd"], "") != fingerprint(phase, [entry], ["cmd"], "")}

        self.assertEqual(changed("tests/native-trials.csv"), set())
        self.assertEqual(changed("tests/README.md"), set())
        self.assertEqual(changed("src/model.cc"), {"build"})
        self.assertEqual(changed("tests/validation/validate.py"), {"validation"})
        self.assertEqual(changed("tests/protocol/fault.test"), {"native"})
        self.assertEqual(changed("tests/parallel-fixtures.py"), {"native"})
        self.assertEqual(changed("tests/ardora_jobs.py"), {"native", "validation"})
        self.assertEqual(changed("tests/maritime/maritime.py"), {"native"})
        self.assertEqual(changed("tests/protocol/vdes/check-uncoordinated-sharing.py"), {"native"})
        self.assertEqual(changed("tests/validation/acoustic/per01.csv"), {"validation"})
        self.assertEqual(changed("tests/module/data/links.arr"), {"native"})
        self.assertEqual(changed("examples/config.ini"), {"validation", "native"})
        baseline = fingerprint("native", [], ["cmd", "4"], "")
        self.assertNotEqual(baseline, fingerprint("native", [], ["cmd", "2"], ""))
        self.assertNotEqual(baseline, fingerprint("native", [], ["cmd", "4"], "inet.examples"))

    def test_phase_mismatch_suppresses_only_affected_rows_and_trends(self):
        self.prior["commit"] = "previous"
        self.prior["history"] = [dict(deepcopy(self.prior), commit=str(i)) for i in range(3)]
        self.current["debug"]["native"].update(inputs="new", elapsed_seconds=4)
        self.prior["debug"]["native"].update(inputs="old", elapsed_seconds=4)
        report = self.report()
        self.assertNotIn("Sustained", report)
        self.assertIn("| debug native | 4.000 | — |", report)
        self.assertIn("| debug build | 2.000 | +0.0% |", report)
        self.assertIn("| debug validation | 2.000 | +0.0% |", report)
        self.assertIn("| release native | 2.000 | +0.0% |", report)
        self.assertIn("| debug | hit | 3/4 (75.0%) | — |", report)

    def test_native_cache_log_counts_final_results(self):
        simulation = runpy.run_path(str(SCRIPT))["simulation"]
        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            for phase in ("build", "native", "validation"):
                (folder / f"{phase}.json").write_text("{}")
            for name in ("framework", "workload", "cpu"):
                (folder / f"{name}.txt").write_text("sample")
            (folder / "ccache.txt").write_text("direct_cache_hit 8\npreprocessed_cache_hit 1\ncache_miss 1\n")
            self.assertNotIn("compiler", simulation(folder)["native"])
            (folder / "native-compiler.log").write_text(
                "# file.cc\ndirect_cache_miss\npreprocessed_cache_hit\n"
                "# probe.cc\ndirect_cache_hit\n# other.cc\ndirect_cache_miss\ncache_miss\n")
            result = simulation(folder)
            self.assertEqual(result["native"]["compiler"], dict(hits=2, calls=3))
            self.assertEqual(result["compiler"], dict(hits=9, calls=10))

    def test_full_debug_checks_the_union_and_counts_both_runners(self):
        simulation = runpy.run_path(str(SCRIPT))["simulation"]
        with tempfile.TemporaryDirectory() as directory:
            first, second = [Path(directory) / name for name in ("debug-1", "debug-2")]
            expected = ["tests/unit/a.test", "tests/unit/b.test"]
            for path, fixture, seconds in zip((first, second), expected, (3, 5)):
                path.mkdir()
                for key in ("framework", "workload", "cpu"):
                    (path / f"{key}.txt").write_text(path.name)
                (path / "build.json").write_text("{}")
                (path / "native.json").write_text(json.dumps(dict(
                    elapsed_seconds=seconds, cpu_seconds=seconds * 2, peak_rss_kib=seconds, inputs=path.name)))
                (path / "ccache.txt").write_text(
                    "direct_cache_hit 2\npreprocessed_cache_hit 1\ncache_miss 1\nremote_storage_hit 1\n")
                (path / "native-compiler.log").write_text(f"direct_cache_hit\n# build\t{fixture}\t0\t1\n")
                (path / "durations.jsonl").write_text(json.dumps(dict(fixture=fixture, elapsed_s=seconds, exit=0)))
            (first / "validation.json").write_text("{}")
            run = simulation(first, second, expected=expected)
            self.assertEqual(run["cpu"], "debug-1 / debug-2")
            self.assertEqual(run["compiler"], dict(hits=6, calls=8, incremental_hits=2))
            native = run["native"]
            self.assertEqual(native["elapsed_seconds"], 5)
            self.assertEqual(native["cpu_seconds"], 16)
            self.assertEqual(native["peak_rss_kib"], 5)
            self.assertEqual(native["shard_seconds"], [3, 5])
            self.assertEqual(native["compiler"], dict(hits=2, calls=2))
            self.assertEqual(native["probe_groups"]["unit"]["builds"], 2)
            self.assertEqual(native["fixture_groups"]["unit"]["median"], 4)
            for fixture, status in [(None, 0), (expected[0], 0), ("other.test", 0), (expected[1], 1)]:
                row = json.dumps(dict(fixture=fixture, exit=status)) if fixture else ""
                (second / "durations.jsonl").write_text(row)
                with self.assertRaisesRegex(ValueError, "missing, duplicate"):
                    simulation(first, second, expected=expected)

    def test_native_warm_alert_requires_comparable_runs_and_material_delay(self):
        current = self.current["debug"]["native"]
        prior = self.prior["debug"]["native"]
        current.update(elapsed_seconds=30, compiler=dict(hits=95, calls=100))
        prior.update(elapsed_seconds=25)
        self.assertNotIn("Warm native", self.report())
        prior["compiler"] = dict(hits=95, calls=100)
        self.assertIn("Warm native slowdown in debug", self.report())
        current["elapsed_seconds"] = 29.99
        self.assertNotIn("Warm native", self.report())
        current["elapsed_seconds"], prior["elapsed_seconds"] = 6, 2
        self.assertNotIn("Warm native", self.report())
        current["elapsed_seconds"] = 10
        prior["compiler"]["hits"] = 94
        self.assertNotIn("Warm native", self.report())
        prior["compiler"]["hits"] = 100
        prior["inputs"] = "other"
        self.assertNotIn("Warm native", self.report())
        current["compiler"]["hits"] = 90
        self.assertIn("Review `native-compiler.log`", self.report())
        current["compiler"] = dict(hits=0, calls=0)
        self.assertNotIn("Review `native-compiler.log`", self.report())

    def test_probe_groups_use_worker_time_and_final_cache_outcomes(self):
        lines = [
            "# support.cc", "cache_miss", "# build\tshared\t0\t1",
            "# ais.cc", "direct_cache_miss", "preprocessed_cache_hit",
            "# build\tprotocol/ais/a.test\t1\t4",
            "# vdes.cc", "cache_miss", "# build\tprotocol/vdes/a.test\t2\t6",
            "# ais.cc", "direct_cache_hit", "# extra.cc", "cache_miss",
            "# build\tprotocol/ais/a.test\t2\t5",
            "# build\tunit/b.test\t7\t7.5",
        ]
        groups = runpy.run_path(str(SCRIPT))["probe_groups"]
        self.assertEqual(groups(lines), {
            "shared": dict(builds=1, seconds=1, hits=0, misses=1),
            "ais": dict(builds=2, seconds=6, hits=2, misses=1),
            "vdes": dict(builds=1, seconds=4, hits=0, misses=1),
            "unit": dict(builds=1, seconds=0.5, hits=0, misses=0),
        })
        self.assertEqual(groups(["# old.cc", "cache_miss"]), {})

    def test_native_trend_needs_six_warm_commits_on_matching_cpu(self):
        for run in (self.current, self.prior):
            run["debug"].update(cpu="A")
            run["debug"]["native"].update(compiler=dict(hits=95, calls=100), elapsed_seconds=11)
        self.prior["commit"] = "previous"
        self.prior["history"] = [dict(deepcopy(self.prior), commit=str(i)) for i in range(4)]
        for run in self.prior["history"][1:]:
            run["debug"]["native"]["elapsed_seconds"] = 10
        self.assertIn("Review gradual native slowdown", self.report())
        oldest = self.prior["history"][-1]["debug"]
        oldest["cpu"] = "B"
        self.assertNotIn("Review gradual native slowdown", self.report())
        oldest["cpu"] = "A"
        oldest["native"]["compiler"]["hits"] = 94
        self.assertNotIn("Review gradual native slowdown", self.report())

    def test_turnaround_counts_selection(self):
        timings = runpy.run_path(str(SCRIPT.parents[1] / "_scripts/ci-turnaround"))["timings"]
        start, end = "2026-01-01T10:00:00Z", "2026-01-01T10:00:07Z"
        checks = ["simulation (debug)", "simulation (release)", "python", "documentation"]
        for selection in ([], ["selection"]):
            names = selection + checks + ["performance"]
            jobs = [dict(name=name, startedAt=start, completedAt=end, steps=[]) for name in names]
            run = dict(attempt=1, conclusion="success", jobs=jobs, createdAt=start, updatedAt=end)
            with redirect_stdout(StringIO()):
                self.assertEqual(dict(timings(run))["workflow"]["runner_seconds"], 7 * len(names))

    def test_turnaround_waits_for_ocean_jobs(self):
        timings = runpy.run_path(str(SCRIPT.parents[1] / "_scripts/ci-turnaround"))["timings"]
        start, end, ocean_end = (f"2026-01-01T10:00:{s}Z" for s in ("00", "07", "12"))
        names = ["debug-1", "debug-2", "release", "ocean-release"]
        checks = [f"simulation ({name})" for name in names] + ["python", "documentation"]
        jobs = [dict(name=name, startedAt=start, completedAt=end, steps=[]) for name in checks]
        ocean = dict(name="Check underwater experiments and deterministic streams", conclusion="success",
                     startedAt=end, completedAt=ocean_end)
        jobs.append(dict(name="simulation (ocean-debug)", startedAt=start, completedAt=ocean_end, steps=[ocean]))
        jobs.append(dict(name="performance", startedAt=ocean_end, completedAt=ocean_end, steps=[]))
        with redirect_stdout(StringIO()):
            rows = dict(timings(dict(attempt=1, conclusion="success", jobs=jobs, createdAt=start, updatedAt=ocean_end)))
        self.assertEqual(rows["workflow"]["verified"], 12)
        self.assertEqual(rows["workflow"]["report_wait"], 0)
        self.assertEqual(rows["ocean-debug"]["checks"], 5)

    def test_read_maritime_medians_and_environment(self):
        samples = runpy.run_path(str(SCRIPT))["script_samples"]
        workload = dict(input_sha256="in", stdout_sha256="out",
                        median=dict(elapsed_s=2, cpu_s=1, peak_rss_kib=1024))
        report = dict(schema=1, repeats=3, environment=dict(cpu="A"),
                      workloads={"ais-101": workload, "vdes-fleet": workload})
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "script-benchmarks.json"
            path.write_text(json.dumps(report))
            measured = samples(path)
            self.assertEqual(list(measured), ["ais-101", "vdes-fleet"])
            self.assertEqual(measured["ais-101"]["elapsed_seconds"], 2)
            self.assertEqual(measured["vdes-fleet"]["output"], "out")
            report["environment"]["cpu"] = "B"
            path.write_text(json.dumps(report))
            self.assertNotEqual(samples(path)["ais-101"]["inputs"], measured["ais-101"]["inputs"])
