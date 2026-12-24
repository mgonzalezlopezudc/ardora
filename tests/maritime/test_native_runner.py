"""Exercise the real native runner with small stand-ins for the OMNeT++ tools."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from maritime import ROOT, Suite


class NativeRunnerTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.directory = Path(work.name)
        self.tool("opp_makemake", """cat > Makefile <<'EOF'
all:
\tmkdir -p "$(O)"
\techo "$(MODE)" > "$(O)/mode"
EOF
""")
        self.tool("opp_test", """
file=${!#}
if [[ $1 == gen ]]; then
    work=$3
    mkdir "$work/case"
    if [[ $file != plain.test ]]; then touch "$work/case/test.cc"; fi
    exit 0
fi
work=$4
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
    echo "diagnostic for $file" > "$work/case/test.err"
    exit 1
fi
""")

    def tool(self, name, script):
        path = self.directory / name
        path.write_text("#!/bin/bash\nset -eu\n" + script)
        path.chmod(0o755)

    def invoke(self, *args, mode=None):
        env = dict(os.environ, PATH=f"{self.directory}:{os.environ['PATH']}",
                   ARDORA_ROOT=str(ROOT), INET_ROOT=str(self.directory))
        env.pop("MODE", None)
        if mode:
            env["MODE"] = mode
        return subprocess.run([ROOT / "tests/run-test", *args], cwd=self.directory, env=env,
                              text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)

    def test_serial_work_paths_and_modes(self):
        result = self.invoke("probe.test", "probe.test", "plain.test")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.count("probe.test .ardora-test.debug.probe debug"), 2)
        self.assertIn("plain.test .ardora-test.debug.plain debug", result.stdout)
        self.assertFalse(list(self.directory.glob(".ardora-test.*")))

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

    def test_failure_stops_dispatch_and_keeps_diagnostics(self):
        for options in ([], ["--jobs", "2"]):
            with self.subTest(options=options):
                result = self.invoke(*options, "fail1.test", "fail2.test", "late.test")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("diagnostic for fail", result.stdout)
                self.assertNotIn("late.test", result.stdout)
                if not options:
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
