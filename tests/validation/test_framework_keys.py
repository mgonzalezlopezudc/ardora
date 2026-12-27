"""Check the package prediction independently of GitHub cache availability."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class FrameworkKeysTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = root = Path(temp.name)
        (root / "ardora").symlink_to(Path(__file__).resolve().parents[2])
        (root / "ardora-apt").mkdir()
        (root / "apt.source").write_text("miss\n")
        (root / "tools/_scripts/github").mkdir(parents=True)
        for file, output in [("tools/_scripts/github/install-packages.sh", "git clang doxygen libopenscenegraph-dev"),
                             ("clang++", "clang"), ("ld.lld", "ld"), ("dpkg-query", '$* $VERSION')]:
            path = root / file
            path.write_text(f'#!/bin/sh\necho "{output}"\n')
            path.chmod(0o755)
        self.env = dict(os.environ, PATH=f"{root}:{os.environ['PATH']}", GITHUB_WORKSPACE=str(root),
                        RUNNER_TEMP=str(root), PAIR="test", ImageVersion="image", VERSION="1",
                        OMNET_CFLAGS="", INET_LDFLAGS="")

    def keys(self, option, **values):
        result = subprocess.check_output(["ardora/_scripts/ci-framework-keys", option],
                                         cwd=self.root, env=dict(self.env, **values), text=True)
        return dict(line.split("=", 1) for line in result.splitlines())

    def test_missing_and_invalid_snapshots_cannot_predict(self):
        self.assertEqual(self.keys("--predict"), {})
        (self.root / "ardora-apt/environment").write_text("wrong\n")
        self.assertEqual(self.keys("--predict"), {})

    def test_installed_dependencies_and_flags_decide_reuse(self):
        packages = subprocess.check_output(["ardora/_scripts/ci-packages", "--list"], cwd=self.root, text=True)
        self.assertEqual(packages.split(), ["clang", "libopenscenegraph-dev", "libssl-dev", "time"])
        original = self.keys("--installed")
        self.assertEqual(set(original), {"omnet", "inet"})
        self.assertEqual(self.keys("--predict"), original)
        (self.root / "apt.source").write_text("fallback\n")
        installed = self.keys("--installed", VERSION="2")
        for library in original:
            self.assertNotEqual(installed[library], original[library])
            self.assertNotEqual(self.keys("--predict", OMNET_CFLAGS="-Og")[library], original[library])
        self.assertEqual(self.keys("--predict"), original)
        linked = self.keys("--predict", INET_LDFLAGS="-Wl,-Bsymbolic-functions")
        self.assertEqual(linked["omnet"], original["omnet"])
        self.assertNotEqual(linked["inet"], original["inet"])
