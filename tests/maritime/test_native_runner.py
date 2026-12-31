"""Exercise the real native runner with small stand-ins for the OMNeT++ tools."""

from contextlib import ExitStack
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from maritime import ROOT, SUITES, Suite, check_batch, run_command, source_state
from mutations import EXTENDED_FAULTS, FAULTS, GATEWAY, RETUNE, run as run_mutation


class SourceStateTest(unittest.TestCase):
    def test_research_archive_uses_tree_identity(self):
        import research
        with tempfile.TemporaryDirectory(dir=ROOT / "tests") as directory:
            root = Path(directory)
            (root / "ARDORA-TREE").write_text("a" * 40)
            (root / "src").mkdir()
            for library in ("libARDORA.so", "libINET.so"):
                (root / "src" / library).write_bytes(b"fixture")
            with patch.object(research, "ROOT", root), patch.dict(os.environ, INET_ROOT=directory):
                env = research.environment("release")
            self.assertEqual(env["revision"], "tree:" + "a" * 40)
            self.assertEqual(env["working_tree"], ["Source archive, local changes not checked"])

    def test_archive_inside_checkout(self):
        with tempfile.TemporaryDirectory(dir=ROOT / "tests") as directory:
            root = Path(directory)
            with self.assertRaisesRegex(ValueError, "reference archive"):
                source_state(root)
            marker = root / "ARDORA-TREE"
            marker.write_text("invalid")
            with self.assertRaisesRegex(ValueError, "identifier"):
                source_state(root)
            marker.write_text("f" * 40)
            revision, status = source_state(root)
            self.assertEqual(revision, "tree:" + "f" * 40)
            self.assertTrue(status)


class MutationTargetsTest(unittest.TestCase):
    def test_each_fault_has_one_target_and_a_control(self):
        for name, file, before, after, fixture, diagnostic in FAULTS + EXTENDED_FAULTS:
            with self.subTest(fault=name):
                source = ROOT / "src/ardora" / file
                self.assertEqual(source.read_text().count(before), 1, f"Expected one match for {before!r} in {file}")
                self.assertNotEqual(before, after)
                control = ROOT / "tests" / (fixture + ".test")
                self.assertTrue(control.is_file(), f"Missing control {control}")
                self.assertTrue(diagnostic.strip())

    def test_only_the_expected_failure_counts_as_detection(self):
        with tempfile.TemporaryDirectory() as work, patch("builtins.print"):
            root = Path(work)
            log = root / "fault.log"

            def invoke(fixture, status, verdict, message):
                def simulate(command, *, stdout, **kwargs):
                    stdout.write(f"{message}\nAggregate result: {verdict}\n")
                    return subprocess.CompletedProcess(command, status)

                with patch("mutations.subprocess.run", side_effect=simulate):
                    run_mutation(root, "release", fixture, log, "expected diagnostic")

            invoke(GATEWAY, 1, "FAIL", "expected diagnostic")
            # OMNeT++ reports a failed recorder post-run comparison as ERROR.
            invoke(RETUNE, 1, "ERROR", "expected diagnostic")
            for status, verdict, message in [(0, "PASS", ""), (1, "FAIL", "unrelated error"),
                                             (1, "ERROR", "expected diagnostic"), (139, "FAIL", "expected diagnostic")]:
                with self.subTest(status=status, verdict=verdict), self.assertRaises(RuntimeError):
                    invoke(GATEWAY, status, verdict, message)


class NativeRunnerTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.directory = Path(work.name)
        self.tool("opp_makemake", """echo "$PWD" >> "$INET_ROOT/makes"
cat > Makefile <<'EOF'
all:
\tmkdir -p "$(O)"
\techo "$(MODE)" > "$(O)/mode"
EOF
""")
        self.tool("opp_test", """
file=${!#}
if [[ $1 == gen ]]; then
    work=$3
    shift 3
    echo "$*" >> "$INET_ROOT/generations"
    for input in "$@"; do
        file=${input##*/}
        case_dir="$work/${file%.test}"
        mkdir "$case_dir"
        if [[ $file != plain.test ]]; then touch "$case_dir/test.cc"; fi
        if [[ $file == extra.test ]]; then touch "$case_dir/extra.cc"; fi
        if [[ $file == retry.test && $# -gt 1 ]]; then exit 1; fi
    done
    exit 0
fi
work=$4
[[ -d "$work/${file%.test}" ]]
if [[ -d arrivals ]]; then
    # Neither copy may finish before both workers have entered the run phase.
    mkdir "arrivals/$work"
    for attempt in {1..100}; do
        arrived=(arrivals/.ardora-test.*)
        if (( ${#arrived[@]} == 2 )); then break; fi
        sleep 0.05
    done
    (( ${#arrived[@]} == 2 ))
fi
if [[ $file == plain.test ]]; then
    [[ ! -e "$work/Makefile" && "$*" != *" -l "* ]]
else
    [[ $(cat "$work/.build/mode") == "$ARDORA_MODE" && "$*" == *" -l $PWD/$work/probe "* ]]
fi
echo "$file $work $ARDORA_MODE"
if [[ $file == fail*.test ]]; then
    echo "diagnostic for $file" > "$work/${file%.test}/test.err"
    echo "comparison failed for $file" > "$work/${file%.test}/postrun-command(1).err"
    exit 1
fi
""")

    def tool(self, name, script):
        path = self.directory / name
        path.write_text("#!/bin/bash\nset -eu\n" + script)
        path.chmod(0o755)

    def invoke(self, *args, mode=None, root=ROOT):
        env = dict(os.environ, PATH=f"{self.directory}:{os.environ['PATH']}",
                   ARDORA_ROOT=str(root), INET_ROOT=str(self.directory))
        env.pop("MODE", None)
        if mode:
            env["MODE"] = mode
        return subprocess.run([root / "tests/run-test", *args], cwd=self.directory, env=env,
                              text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)

    def test_serial_work_paths_and_modes(self):
        with patch.dict(os.environ, ARDORA_JOBS="1"):
            result = self.invoke("probe.test", "probe.test", "plain.test")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.count("probe.test .ardora-test.debug.probe debug"), 2)
        self.assertIn("plain.test .ardora-test.debug.plain debug", result.stdout)
        self.assertFalse(list(self.directory.glob(".ardora-test.*")))

    def test_serial_invocation_ignores_inherited_batch_probe(self):
        other = self.directory / "unrelated"
        other.mkdir()
        (other / ".complete").touch()
        with patch.dict(os.environ, ARDORA_VDES_PROBE_DIR=str(other)):
            result = self.invoke("probe.test")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(list(other.iterdir()), [other / ".complete"])

    def test_parallel_duplicate_avoids_existing_directory(self):
        (self.directory / "arrivals").mkdir()
        owned = self.directory / ".ardora-test.release.probe"
        owned.mkdir()
        (owned / "keep").touch()
        result = self.invoke("--jobs", "2", "probe.test", "probe.test", mode="release")
        self.assertEqual(result.returncode, 0, result.stdout)
        paths = {line for line in result.stdout.splitlines() if line.startswith("probe.test .ardora-test.")}
        self.assertEqual(len(paths), 2)
        self.assertTrue(all(line.endswith(" release") for line in paths))
        self.assertTrue((owned / "keep").exists())
        self.assertEqual(list(self.directory.glob(".ardora-test.*")), [owned])

    def test_environment_dispatches_plain_list_and_explicit_serial_wins(self):
        arrivals = self.directory / "arrivals"
        arrivals.mkdir()
        with patch.dict(os.environ, ARDORA_JOBS="2"):
            result = self.invoke("probe.test", "plain.test")
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(result.stdout.count("(exit 0)"), 2)
            shutil.rmtree(arrivals)
            result = self.invoke("-j1", "fail.test", "late.test")
            self.assertEqual(result.returncode, 1, result.stdout)
            self.assertNotIn("late.test", result.stdout)
            self.assertNotIn("(exit ", result.stdout)

    def test_existing_claim_uses_private_directory_without_removing_claim(self):
        claim = self.directory / ".ardora-test.debug.plain.lock"
        claim.write_text("other worker")
        result = self.invoke("plain.test")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertNotIn(".ardora-test.debug.plain ", result.stdout)
        self.assertEqual(claim.read_text(), "other worker")
        self.assertEqual(list(self.directory.glob(".ardora-test.*")), [claim])

    def test_failure_stops_dispatch_and_keeps_diagnostics(self):
        for options in (["--jobs", "1"], ["--jobs", "2"]):
            with self.subTest(options=options):
                result = self.invoke(*options, "fail1.test", "fail2.test", "late.test")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("diagnostic for fail", result.stdout)
                self.assertIn("comparison failed for fail", result.stdout)
                self.assertNotIn("late.test", result.stdout)
                if options[-1] == "1":
                    self.assertNotIn("fail2.test", result.stdout)
                self.assertFalse(list(self.directory.glob(".ardora-test.*")))
        self.assertEqual(self.invoke("--jobs", "0", "probe.test").returncode, 2)

    def test_suite_passes_jobs_without_changing_selection(self):
        with patch("maritime.run_command") as run, patch("builtins.print"):
            Suite(self.directory, "release", jobs=2).native(False)
        self.assertEqual(run.call_count, 3)
        for call, category in zip(run.call_args_list, ("unit", "module", "protocol")):
            command, cwd, log = call.args
            self.assertEqual(command[:5], ["env", "MODE=release", "tests/run-test", "--jobs", "2"])
            self.assertEqual(command[5:], sorted(str(p.relative_to(ROOT)) for p in
                                                (ROOT / "tests" / category).rglob("*.test")))
            self.assertEqual((cwd, log), (ROOT, self.directory / f"{category}.log"))

    def test_one_worker_reaches_nested_schedulers(self):
        suite = Suite(self.directory, "release", jobs=1)
        with patch("maritime.run_command") as run, patch("builtins.print"):
            suite.native(False)
            suite.coastal()
            suite.observatoryv()
            suite.observatoryvi()
        parallel = {"nativeocean", "observatoryiii", "observatoryv", "observatoryvi"}
        forwarded = []
        for call in run.call_args_list:
            command, cwd, log = call.args
            if cwd == ROOT or cwd.name in parallel:
                self.assertEqual(command[command.index("--jobs") + 1], "1")
                forwarded.append(log.stem)
            else:
                self.assertNotIn("--jobs", command)
        self.assertCountEqual(forwarded, ["unit", "module", "protocol", *parallel])

    def test_keep_going_reports_failure_after_all_fixtures(self):
        for jobs in ("1", "2"):
            result = self.invoke("--jobs", jobs, "--keep-going", "fail.test", "probe.test", "plain.test")
            self.assertEqual(result.returncode, 1, result.stdout)
            self.assertIn("diagnostic for fail.test", result.stdout)
            self.assertIn("--- probe.test (exit 0)", result.stdout)
            self.assertIn("--- plain.test (exit 0)", result.stdout)

    def test_profile_keeps_failed_and_successful_results_separate(self):
        profile = self.directory / "profile.jsonl"
        result = self.invoke("--jobs", "2", "--keep-going", "--profile", str(profile), "plain.test", "fail.test")
        self.assertEqual(result.returncode, 1, result.stdout)
        rows = [json.loads(line) for line in profile.read_text().splitlines()]
        self.assertCountEqual([(row["fixture"], row["exit"]) for row in rows],
                              [("plain.test", 0), ("fail.test", 1)])
        for row in rows:
            self.assertGreaterEqual(row["elapsed_s"], row["generate_s"] + row["build_s"])
            self.assertNotIn("startup_s", row)
        self.assertIn("diagnostic for fail.test", result.stdout)

    def test_profile_preserves_simulator_output_and_status(self):
        (self.directory / "bin").mkdir()
        self.tool("bin/ardora", 'cat "$1"\nexit "$2"\n')
        output = self.directory / "output"
        timing = self.directory / "timing"
        env = dict(os.environ, ARDORA_ROOT=str(self.directory), ARDORA_TIMING=str(timing))
        start = b"Running simulation...\n"
        complete = start + b"Calling finish() at end of Run #0...\n"
        for data, status in [(complete * 2, 0), (complete + start + b"failure", 7)]:
            output.write_bytes(data)
            result = subprocess.run([ROOT / "tests/profile-simulator", output, str(status)], env=env,
                                    stdout=subprocess.PIPE, timeout=10)
            self.assertEqual(result.stdout, data)
            self.assertEqual(result.returncode, status)
        success, interrupted = map(json.loads, timing.read_text().splitlines())
        self.assertEqual(success["finished_runs"], 2)
        self.assertGreaterEqual(success["simulation_s"], 0)
        self.assertIsNone(interrupted["simulation_s"])

    def test_longest_first_only_reorders_selected_fixtures(self):
        history = self.directory / "previous.jsonl"
        history.write_text("".join(json.dumps(dict(fixture=name, elapsed_s=seconds, exit=status)) + "\n"
                                   for name, seconds, status in [("gone.test", 9, 0), ("plain.test", 3, 0),
                                                                 ("probe.test", 4, 1)]))
        result = self.invoke("--jobs", "1", "--longest-first", str(history), "--durations", "current.jsonl",
                             "plain.test", "new.test", "probe.test", "plain.test")
        self.assertEqual(result.returncode, 0, result.stdout)
        rows = [json.loads(line) for line in (self.directory / "current.jsonl").read_text().splitlines()]
        self.assertEqual([row["fixture"] for row in rows], ["new.test", "probe.test", "plain.test", "plain.test"])
        self.assertTrue(all(row["elapsed_s"] > 0 and "generate_s" not in row for row in rows))
        self.assertNotEqual(self.invoke("--jobs", "1", "--durations", "current.jsonl", "new.test").returncode, 0)

    def test_longest_first_distinguishes_missing_times_from_zero(self):
        order = runpy.run_path(str(ROOT / "tests/parallel-fixtures.py"))["longest_first"]
        files = ["zero.test", "b.test", "new.test", "a.test", "slow.test", "invalid.test"]
        self.assertEqual(order(files, []), files)
        history = [json.dumps(dict(fixture=name, elapsed_s=seconds, exit=0)) for name, seconds in
                   [("a.test", 1), ("b.test", 1), ("slow.test", 8), ("zero.test", 0), ("invalid.test", -1)]]
        self.assertEqual(order(files, history),
                         ["new.test", "invalid.test", "slow.test", "b.test", "a.test", "zero.test"])

    def test_new_failure_is_reported_before_known_work_and_batch_continues(self):
        history = self.directory / "previous.jsonl"
        history.write_text('{"fixture":"plain.test","exit":0,"elapsed_s":12}\n')
        result = self.invoke("--jobs", "1", "--longest-first", str(history), "--keep-going",
                             "plain.test", "fail.test")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertLess(result.stdout.index("diagnostic for fail.test"), result.stdout.index("--- plain.test (exit 0)"))

    def test_batch_announces_failure_before_exit_and_preserves_log(self):
        log = self.directory / "unit.log"
        self.tool("batch", r"""
echo '--- first.test (exit 0)'
echo '--- broken.test (exit 1)'
printf 'diagnostic\377\n' >&2
for attempt in {1..100}; do
    if [[ -f announced ]]; then break; fi
    sleep 0.05
done
[[ -f announced ]] || exit 2
echo '--- last.test (exit 0)'
exit 1
""")

        def announce(message, *, flush):
            if message.startswith("---"):
                self.assertEqual(message, f"--- broken.test (exit 1) — see {log}")
                self.assertTrue(flush)
                (self.directory / "announced").touch()

        with patch("builtins.print", side_effect=announce), self.assertRaisesRegex(ValueError, "exit 1"):
            run_command(["./batch"], self.directory, log, report_fixture_failures=True)
        self.assertEqual(log.read_bytes(), b"--- first.test (exit 0)\n--- broken.test (exit 1)\n"
                                           b"diagnostic\xff\n--- last.test (exit 0)\n")

    def test_reuse_launcher_preserves_arguments_and_defers_environment_overrides(self):
        (self.directory / "bin").mkdir()
        self.tool("bin/inet", r"""
echo "$1" >> "$INET_ROOT/launches"
if [[ -n ${TOOL:-} && $TOOL != custom ]]; then
    $TOOL "$INET_ROOT/simulator" "two words" "" "$1"
else
    echo "ordinary launcher"
fi
""")
        self.tool("simulator", """
[[ $1 == 'two words' && -z $2 && $3 == --debug && $4 == -l && ${!#} == 'case name' ]]
echo "cached command"
""")
        self.tool("opp_test", """
if [[ $1 == gen ]]; then mkdir "$3/${4%.test}"; exit 0; fi
"$ARDORA_ROOT/bin/ardora" "case name"
""")
        (self.directory / "environment.test").write_text("%env: INET_OMNETPP_OPTIONS=-v\n")
        (self.directory / "plain.test").touch()
        with patch.dict(os.environ, TOOL=""):
            result = self.invoke("--jobs", "1", "--reuse-launcher", "plain.test", "plain.test", "environment.test")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.count("cached command"), 2)
        self.assertEqual(result.stdout.count("ordinary launcher"), 1)
        self.assertEqual((self.directory / "launches").read_text().splitlines(), ["--debug", "--debug"])
        with patch.dict(os.environ, TOOL="custom"):
            result = self.invoke("--jobs", "1", "--reuse-launcher", "plain.test", mode="release")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("ordinary launcher", result.stdout)
        self.assertEqual((self.directory / "launches").read_text().splitlines()[-1], "--release")

    def test_only_standalone_activities_can_omit_all_model_packages(self):
        exclusions = runpy.run_path(str(ROOT / "tests/parallel-fixtures.py"))["fixture_exclusions"]
        suite = ROOT / "tests/module"
        activity = "%activity:\n"
        self.assertTrue(exclusions(suite, activity, "radio").endswith(";inet;ardora"))
        for directive in ("%file: test.ned", "network = Custom", "include scenario.ini",
                          "%prerun-command: prepare", "cModuleType::get(name)"):
            self.assertTrue(exclusions(suite, activity + directive, "radio").endswith(";radio"))
        for dependency in ("inet.node.inet.StandardHost", "examples/mobility", "GeoMapCanvasVisualizer", "ned-path",
                           "import ardora.showcases.ais.trafficdensity.AisTrafficDensity;"):
            self.assertEqual(exclusions(suite, dependency, "radio"), "")

    def test_live_nmea_adapter_and_emulation_dependency_stay_together(self):
        exclusions = runpy.run_path(str(ROOT / "tests/parallel-fixtures.py"))["fixture_exclusions"]
        suite = ROOT / "tests/module"
        for source in ("%activity:\n", "%file: test.ned\n"):
            omitted = exclusions(suite, source, "inet.emulation").split(";")
            self.assertIn("ardora.aisnmea", omitted)
        for package in ("ardora.aisnmea.AisNmeaLiveUdp", "ardora.examples.aisnmea.AisNmeaLive"):
            self.assertEqual(exclusions(suite, f"import {package};", "inet.emulation"), "")

    def test_protocol_scenario_imports_keep_the_network_available(self):
        exclusions = runpy.run_path(str(ROOT / "tests/parallel-fixtures.py"))["fixture_exclusions"]
        suite = ROOT / "tests/protocol/vdes"
        fixture = "%activity:\n%file: test.ned\n"
        self.assertEqual(exclusions(suite, fixture + "import ardora.examples.vdes.VdesHarbor;", "radio"), "")
        self.assertTrue(exclusions(suite, fixture + "import ardora.node.vdes.VdesVessel;", "radio").endswith(";radio"))

    def copy_runner(self):
        # Batch scratch directories live beside the runner. Other batches
        # can start and finish in the checkout while this test is running.
        target = self.directory / "tests"
        target.mkdir(exist_ok=True)
        for name in ("run-test", "parallel-fixtures.py", "ardora_jobs.py"):
            shutil.copy(ROOT / "tests" / name, target)
        return target

    def test_batch_isolates_case_directories_and_reuses_simple_rules(self):
        runner_directory = self.copy_runner()
        result = self.invoke("--jobs", "1", "--batch-generate", "--reuse-probe-rules", "--keep-going",
                             "first.test", "plain.test", "extra.test", "fail.test", "last.test", root=self.directory)
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("diagnostic for fail.test", result.stdout)
        self.assertIn("--- last.test (exit 0)", result.stdout)
        self.assertEqual(len((self.directory / "generations").read_text().splitlines()), 1)
        makes = (self.directory / "makes").read_text().splitlines()
        self.assertEqual([Path(path).name for path in makes], [".ardora-test.debug.first", ".ardora-test.debug.extra"])
        self.assertFalse(list(runner_directory.glob(".ardora-test.*")))
        self.assertFalse(list(self.directory.glob(".ardora-test.*")))

    def test_collisions_leave_unrelated_cases_in_the_batch(self):
        files = ("first.test", "plain.test", "first.test", "a-b.test", "last.test")
        result = self.invoke("--jobs", "2", "--batch-generate", *files)
        self.assertEqual(result.returncode, 0, result.stdout)
        calls = (self.directory / "generations").read_text().splitlines()
        self.assertEqual([Path(p).name for p in calls[0].split()], ["plain.test", "last.test"])
        self.assertCountEqual(calls[1:], ["first.test", "first.test", "a-b.test"])
        self.assertEqual(result.stdout.count("(exit 0)"), len(files))

    @unittest.skipUnless(sys.platform == "linux" and shutil.which("flock"), "requires Linux flock")
    def test_vdes_probes_require_the_same_suite_and_complete_source(self):
        group = runpy.run_path(str(ROOT / "tests/parallel-fixtures.py"))["vdes_probes"]
        suite = self.directory / "vdes"
        suite.mkdir()
        (suite / "ExampleTestSupport.h").touch()
        source = b'#include "ExampleTestSupport.h"\n'
        inputs = set()
        for name in ("one", "two", "other", "shadow", "extra", "modified", "modified2", "different"):
            path = (self.directory if name == "other" else suite) / (name + ".test")
            path.touch()
            inputs.add(str(path))
            case = self.directory / name
            case.mkdir()
            (case / "test.cc").write_bytes(source)
        (self.directory / "one/test.ned").touch()
        (self.directory / "two/omnetpp.ini").touch()
        (self.directory / "extra/other.cc").touch()
        (self.directory / "shadow/ExampleTestSupport.h").touch()
        for name in ("modified", "modified2"):
            (self.directory / name / "test.cc").write_bytes(source + b"class Extra {};\n")
        (self.directory / "different/test.cc").write_bytes(source + b"\n")
        with patch.dict(os.environ, MODE="debug"), ExitStack() as cleanup:
            dirs = group(inputs, self.directory, suite, cleanup)
            self.assertEqual(set(dirs), {str(suite / "one.test"), str(suite / "two.test")})
            folder, = set(dirs.values())
            self.assertEqual((Path(folder) / "test.cc").read_bytes(), source)
            # A second batch must neither consume nor remove the first batch's work.
            with ExitStack() as second:
                self.assertEqual(group(inputs, self.directory, suite, second), {})
            self.assertTrue(Path(folder).exists())
        self.assertFalse(Path(folder).exists())

    def run_vdes(self, mode, jobs, *names):
        suite = self.copy_runner() / "protocol/vdes"
        suite.mkdir(parents=True, exist_ok=True)
        (suite / "ExampleTestSupport.h").write_text('#include "Nested.h"\n')
        (suite / "Nested.h").write_text("original\n")
        (suite / "External.msg").touch()
        (suite / "External_m.h").touch()
        paths = [suite / (name + ".test") for name in names]
        for path in paths:
            path.write_text('#include "ExampleTestSupport.h"\n')
        self.tool("opp_makemake", """cat > Makefile <<'EOF'
libprobe$(if $(filter debug,$(MODE)),_dbg).so: test.cc ../ExampleTestSupport.h
\tmkdir -p .build
\techo '$@: ../Nested.h ../External_m.h' > .build/test.o.d
\tcp ../Nested.h $@
\tif [ -f ../no-deps ]; then rm .build/test.o.d; fi
\tif [ -f ../break-build ]; then rm ../break-build; exit 1; fi
# Match opp_makemake's rule for a header owned by a different build.
%_m.h: %.msg
\techo "Regenerated external header" >> ../external.log
-include .build/test.o.d
EOF
""")
        self.tool("opp_test", """
if [[ $1 == gen ]]; then
    work=$3
    shift 3
    for path in "$@"; do
        case_dir="$work/$(basename "$path" .test)"
        mkdir "$case_dir"
        cp "$path" "$case_dir/test.cc"
    done
    exit 0
fi
library=libprobe.so
if [[ $ARDORA_MODE == debug ]]; then library=libprobe_dbg.so; fi
cmp "$4/$library" Nested.h
echo "checked ${!#} $(cat "$4/$library")"
echo overwritten > "$4/$library"
case ${!#} in
    change.test) echo changed > Nested.h ;;
    fail.test) exit 1 ;;
esac
""")
        stats = self.directory / "stats"
        stats.mkdir(exist_ok=True)
        with patch.dict(os.environ, ARDORA_PROBE_STATS=str(stats)):
            result = self.invoke("--jobs", jobs, "--reuse-vdes-probes", "--keep-going",
                                 *map(str, paths), mode=mode, root=self.directory)
        self.assertFalse(list(suite.glob(".ardora-test.*")))
        self.assertFalse((suite / "external.log").exists(), result.stdout)
        builds = sum(log.read_text().count("# build\t") for log in stats.glob("*.log"))
        return result, builds

    @unittest.skipUnless(sys.platform == "linux" and shutil.which("flock"), "requires Linux flock")
    def test_vdes_concurrent_workers_build_once_and_keep_individual_verdicts(self):
        result, builds = self.run_vdes("debug", "3", "one", "fail", "last")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertEqual(builds, 1, result.stdout)
        self.assertEqual(result.stdout.count("Reused VDES probe"), 2)
        self.assertEqual(result.stdout.count("(exit 0)"), 2)
        self.assertIn("fail.test (exit 1)", result.stdout)

    @unittest.skipUnless(sys.platform == "linux" and shutil.which("flock"), "requires Linux flock")
    def test_vdes_missing_dependencies_force_a_rebuild(self):
        suite = self.directory / "tests/protocol/vdes"
        suite.mkdir(parents=True)
        (suite / "no-deps").touch()
        result, builds = self.run_vdes("release", "1", "one", "two")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(builds, 2, result.stdout)
        self.assertNotIn("Reused VDES probe", result.stdout)

    @unittest.skipUnless(sys.platform == "linux" and shutil.which("flock"), "requires Linux flock")
    def test_vdes_retries_failed_build_and_rechecks_transitive_header(self):
        suite = self.directory / "tests/protocol/vdes"
        suite.mkdir(parents=True)
        (suite / "break-build").touch()
        result, builds = self.run_vdes("release", "1", "broken", "change", "next", "last")
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertEqual(builds, 2, result.stdout)
        self.assertNotIn("checked broken.test", result.stdout)
        self.assertIn("checked change.test original", result.stdout)
        self.assertIn("checked next.test changed", result.stdout)
        self.assertIn("checked last.test changed", result.stdout)
        self.assertEqual(result.stdout.count("Reused VDES probe"), 1)

    def test_ambiguous_names_and_failed_generation_use_isolated_extraction(self):
        for files, attempts in [(("first.test", "first.test"), 2), (("a-b.test", "a_b.test"), 2),
                                (("retry.test", "plain.test"), 3)]:
            with self.subTest(files=files):
                result = self.invoke("--jobs", "2", "--batch-generate", *files)
                self.assertEqual(result.returncode, 0, result.stdout)
                log = self.directory / "generations"
                self.assertEqual(len(log.read_text().splitlines()), attempts)
                log.unlink()

    def test_batch_suite_continues_across_categories_but_fails_overall(self):
        with patch("maritime.run_command", side_effect=[ValueError("unit failure"), None, None]) as run, \
                patch("maritime.check_batch"), \
                patch("builtins.print"), self.assertRaisesRegex(ValueError, "unit failure"):
            Suite(self.directory, "debug", jobs=4).native(False, batch=True)
        self.assertEqual(run.call_count, 3)
        for call, category in zip(run.call_args_list, ("unit", "module", "protocol")):
            command = call.args[0]
            paths = command[command.index("--durations") + 2:]
            recorded = json.loads((self.directory / f"{category}.json").read_text())
            self.assertEqual(paths, recorded["selected"])
            self.assertIn("--keep-going", command)
            self.assertTrue(call.kwargs["report_fixture_failures"])
            self.assertNotIn("--reuse-vdes-probes", command)
            self.assertIn("--limit-ned", command)
            self.assertIn("--reuse-launcher", command)

    def test_timing_history_orders_each_batch_without_changing_selection(self):
        history = self.directory / "previous.jsonl"
        history.write_text('{"fixture":"removed.test","exit":0,"elapsed_s":100}\n')
        with patch("maritime.run_command") as run, patch("maritime.check_batch"), patch("builtins.print"):
            Suite(self.directory, "debug", jobs=4).native(False, batch=True, longest_first=history,
                                                         reuse_vdes_probes=True)
        self.assertEqual(run.call_count, 3)
        for call, category in zip(run.call_args_list, ("unit", "module", "protocol")):
            command = call.args[0]
            self.assertEqual(command[command.index("--longest-first") + 1], str(history))
            self.assertEqual("--reuse-vdes-probes" in command, category == "protocol")
            selected = json.loads((self.directory / f"{category}.json").read_text())["selected"]
            self.assertEqual(command[command.index("--durations") + 2:], selected)
            self.assertNotIn("removed.test", selected)

    def test_shards_cover_each_category_once_with_independent_history(self):
        batches = []
        history = self.directory / "previous.jsonl"
        history.write_text('{"fixture":"removed.test","exit":0,"elapsed_s":100}\n')
        for shard in (1, 2):
            with patch("maritime.run_command") as run, patch("maritime.check_batch"), patch("builtins.print"):
                Suite(self.directory, "debug", jobs=4).native(
                    False, batch=True, shard=shard, longest_first=history if shard == 1 else None)
            self.assertEqual(run.call_count, 3)
            commands = [call.args[0] for call in run.call_args_list]
            batches.append([cmd[cmd.index("--durations") + 2:] for cmd in commands])
        for category, left, right in zip(("unit", "module", "protocol"), *batches):
            expected = sorted(str(f.relative_to(ROOT)) for f in (ROOT / "tests" / category).rglob("*.test"))
            self.assertTrue(left and right)
            self.assertEqual(sorted(left + right), expected)

    def test_resilience_selection_is_complete_and_opt_in(self):
        self.assertNotIn("resilience", SUITES)
        with patch("maritime.run_command") as run, patch("maritime.check_batch") as check:
            Suite(self.directory, "release", jobs=3).resilience()
        expected = sorted(str(p.relative_to(ROOT)) for p in (ROOT / "tests/resilience").glob("*.test"))
        self.assertTrue(expected)
        self.assertEqual([arg for arg in run.call_args.args[0] if arg.endswith(".test")], expected)
        check.assert_called_once_with(expected, self.directory / "resilience.jsonl", self.directory / "resilience.log")

    def test_batch_requires_each_success_and_rejects_skips(self):
        durations = self.directory / "durations.jsonl"
        log = self.directory / "fixture.log"
        files = ["a.test", "b.test"]
        success = "PASS: 1   FAIL: 0   ERROR: 0   EXPECTEDFAIL: 0   SKIPPED: 0\n"
        log.write_text(success * 2)
        for actual in [files[:1], ["a.test", "a.test"], files[::-1]]:
            durations.write_text("".join(json.dumps(dict(fixture=name, exit=0)) + "\n" for name in actual))
            if actual != files[::-1]:
                with self.assertRaisesRegex(ValueError, "Missing, duplicate"):
                    check_batch(files, durations, log)
        check_batch(files, durations, log)
        log.write_text(success + success.replace("SKIPPED: 0", "SKIPPED: 1"))
        with self.assertRaisesRegex(ValueError, "skipped"):
            check_batch(files, durations, log)
