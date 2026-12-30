import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from check_project import problems


class ProjectChecks(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name).resolve()
        self.page = self.root / "doc/project/index.md"
        self.page.parent.mkdir(parents=True)
        self.model = self.root / "src/ardora/node/Ship.ned"
        self.model.parent.mkdir(parents=True)

    def test_links(self):
        self.page.write_text(
            "# At sea\n[8, 32) seconds\n\n[Heading](#at-sea)\n"
            "`[example](missing)`\n\n[Source](../../src/ardora/node/Ship.ned)\n")
        self.model.write_text("package ardora.node;\nimport inet.node.StandardHost;")
        self.assertEqual(list(problems(self.root)), [])
        self.model.unlink()
        self.page.write_text(self.page.read_text() + "[Wrong](#other)\n")
        errors = list(problems(self.root))
        self.assertEqual(len(errors), 2)
        self.assertIn("missing local target", errors[0])
        self.assertIn("missing heading", errors[1])

    def test_extracted_package(self):
        self.model.write_text("package inet.node;\nimport inet.node.Ship;")
        errors = list(problems(self.root))
        self.assertEqual(len(errors), 2)
        self.assertIn("expected package ardora.node", errors[0])
        self.assertIn("inet.node.Ship", errors[1])

    def test_generated_probes_are_transient_but_fixture_sources_are_checked(self):
        self.model.write_text("package ardora.node;")
        self.model.with_suffix(".h").touch()
        suite = self.root / "tests/protocol/ais"
        probe = suite / ".ardora-test.debug.Ship/Ship/test.cc"
        probe.parent.mkdir(parents=True)
        (suite / ".ardora-test.debug.probe.Ship.h").mkdir()
        probe.write_text('#include "inet/node/Ship.h"')
        self.assertEqual(list(problems(self.root)), [])
        (suite / "Ship.test").write_text(probe.read_text())
        self.assertEqual(list(problems(self.root)), ["tests/protocol/ais/Ship.test: check inet/node/Ship.h against ardora/node/Ship.h"])

    def test_examples_and_includes(self):
        guide = self.page.parent / "guide/example.md"
        guide.parent.mkdir()
        guide.write_text("Run tests/unit/Ship.test with `examples/ship.ini`")
        self.model.with_suffix(".h").write_text('#include "inet/node/Ship.h"')
        self.assertEqual(len(list(problems(self.root))), 3)


if __name__ == "__main__":
    unittest.main()
