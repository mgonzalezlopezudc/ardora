"""Verify when a push or pull request requires the full native suite."""
from pathlib import Path
import subprocess
import tempfile
import unittest


SELECT = Path(__file__).resolve().parents[2] / "_scripts/ci-native-selection"


class NativeSelectionTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.command("git", "init", "-q")
        self.base = self.commit("README.md")

    def command(self, *args):
        return subprocess.run(args, cwd=self.root, text=True, capture_output=True, check=True).stdout.strip()

    def commit(self, file):
        path = self.root / file
        path.parent.mkdir(parents=True, exist_ok=True)
        path.touch()
        self.command("git", "add", "-A")
        self.command("git", "-c", "user.name=Test", "-c", "user.email=t@example.org",
                     "-c", "commit.gpgsign=false", "commit", "-qm", file)
        return self.command("git", "rev-parse", "HEAD")

    def test_docs_and_unknown_base(self):
        self.commit("tests/protocol/ais/guide.md")
        self.commit("tests/maritime/README.md")
        self.assertEqual(self.command(SELECT, self.base), "focused")
        self.assertEqual(self.command(SELECT, "0" * 40), "full")
        self.assertEqual(self.command(SELECT, ""), "full")

    def test_manual_only_requires_a_known_nonempty_diff(self):
        self.assertEqual(self.command(SELECT, self.base), "focused")
        before = self.base
        for file in ("doc/src/users-guide/a.rst", "doc/_static/theme.css", "doc/_templates/page.html",
                     "doc/index.rst", "doc/conf.py"):
            head = self.commit(file)
            self.assertEqual(self.command(SELECT, before), "manual", file)
            self.assertEqual(self.command(SELECT, self.base), "manual")
            before = head
        self.assertEqual(self.command(SELECT, "0" * 40), "full")
        self.commit("doc/project/enforcement/models.py")
        self.assertEqual(self.command(SELECT, self.base), "focused")
        self.commit("tests/protocol/new.test")
        self.assertEqual(self.command(SELECT, self.base), "full")

    def test_manual_entry_points_are_exact_paths(self):
        for file in ("doc/conf.py.bak", "doc/sub/index.rst", "doc/index.rst/other", "doc/conf.py/other"):
            before = self.command("git", "rev-parse", "HEAD")
            self.commit(file)
            self.assertEqual(self.command(SELECT, before), "focused", file)

    def test_shared_files_and_whole_push(self):
        for file in ("src/radio.cc", "tests/protocol/ais/fixture/Peer.ned", "tests/unit/Example.test",
                     "tests/run-test", "tests/maritime/mutations.py", "showcases/site/input.csv", "bin/ardora",
                     ".github/workflows/verification.yml"):
            before = self.command("git", "rev-parse", "HEAD")
            self.commit(file)
            self.assertEqual(self.command(SELECT, before), "full", file)
        self.commit("doc/guide.rst")
        self.assertEqual(self.command(SELECT, self.base), "full")
        self.assertEqual(self.command(SELECT, "HEAD^"), "focused")

    def test_removal_even_if_renamed_to_documentation(self):
        for file in ("doc/src/old.md", "doc/conf.py", "doc/index.rst"):
            before = self.commit("tests/unit/Old.test")
            (self.root / "tests/unit/Old.test").unlink()
            self.commit(file)
            self.assertEqual(self.command(SELECT, before), "full", file)
