"""Exercise the hosted setup scripts without GitHub or system package changes."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


SCRIPTS = Path(__file__).resolve().parents[2] / "_scripts"


class SetupTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.scripts = self.root / "ardora/_scripts"
        self.scripts.mkdir(parents=True)
        for name in ("ci-setup", "ci-fetch", "ci-packages"):
            shutil.copy(SCRIPTS / name, self.scripts)
        self.tool("tools/_scripts/github/install-packages.sh", 'echo "make clang"')
        self.tool("sudo", """
            echo "$*" >> "$RUNNER_TEMP/packages"
            if [[ "$*" == *--no-download* ]]; then exit "${OFFLINE_STATUS:-2}"; fi
            if [[ "$*" == *Dir::Cache::Archives*install* && -n ${PARTIAL_STATUS:-} ]]; then exit "$PARTIAL_STATUS"; fi
            if [[ "$*" == *install* ]]; then exit "${INSTALL_STATUS:-0}"; fi
        """)
        self.tool("git", """
            if [[ $1 == init ]]; then mkdir "$4"; exit; fi
            if [[ $3 == fetch ]]; then
                [[ ! -e $2/shallow.lock ]]
                touch "$2/shallow.lock"
                if [[ $2 == */15 ]]; then exit 124; fi
                echo "${!#}" > "$2/pin"
            else
                [[ "$3" == checkout && "${!#}" == "$(cat "$2/pin")" ]]
            fi
        """)

    def tool(self, name, script):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("#!/bin/bash\nset -eu\n" + script)
        path.chmod(0o755)

    def invoke(self, script, *args, **overrides):
        env = dict(os.environ, PATH=f"{self.root}:{os.environ['PATH']}", RUNNER_TEMP=str(self.root),
                   OMNET_REVISION="omnet-pin", INET_REVISION="inet-pin", **overrides)
        return subprocess.run([self.scripts / script, *args], env=env, cwd=self.root, timeout=15,
                              text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    def test_isolated_fetch_retry_and_incomplete_snapshot(self):
        result = self.invoke("ci-setup", "hit", PARTIAL_STATUS="1")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout.count("Retrying"), 2)
        self.assertEqual(self.invoke("ci-setup", "--wait").returncode, 0)
        self.assertEqual((self.root / "apt.source").read_text().strip(), "fallback")
        lines = (self.root / "packages").read_text().splitlines()
        self.assertIn("--no-download", lines[0])
        self.assertIn("Dir::Cache::Archives", lines[1])
        self.assertIn("update", lines[2])
        self.assertIn("make clang libssl-dev", lines[3])
        self.assertNotIn("Dir::Cache::Archives", lines[3])
        self.assertNotEqual(self.invoke("ci-fetch", "inet", "repository", "another").returncode, 0)
        self.assertEqual((self.root / "inet/pin").read_text().strip(), "inet-pin")

    def test_package_source_records_cold_install_and_offline_hit(self):
        source = self.root / "apt.source"
        self.assertEqual(self.invoke("ci-packages", "miss").returncode, 0)
        self.assertEqual(source.read_text().strip(), "miss")
        self.assertEqual(self.invoke("ci-packages", "hit", OFFLINE_STATUS="0").returncode, 0)
        self.assertEqual(source.read_text().strip(), "hit")

    def test_partial_snapshot_reuses_the_archives_without_refreshing_lists(self):
        self.assertEqual(self.invoke("ci-packages", "hit").returncode, 0)
        self.assertEqual((self.root / "apt.source").read_text().strip(), "partial")
        offline, online = (self.root / "packages").read_text().splitlines()
        self.assertIn("Dir::Cache::Archives", online)
        self.assertEqual(offline.replace("--no-download ", ""), online)

    def test_failed_or_interrupted_install_fails_setup(self):
        self.assertEqual(self.invoke("ci-setup", "miss", INSTALL_STATUS="7").returncode, 0)
        self.assertEqual(self.invoke("ci-setup", "--wait").returncode, 7)
        self.assertFalse((self.root / "apt.source").exists())
        (self.root / "apt.status").unlink()
        self.assertNotEqual(self.invoke("ci-setup", "--wait").returncode, 0)
