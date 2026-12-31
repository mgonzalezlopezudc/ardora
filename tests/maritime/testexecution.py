import sys
import tempfile
import unittest
from pathlib import Path

from execution import execute_isolated


class ExecutionTest(unittest.TestCase):
    def test_isolate_nested_inputs_and_outputs(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            scenario = root / "maritimegateway"
            scenario.mkdir()
            (scenario / "doc").mkdir()
            (scenario / "doc/media").symlink_to(root / "absent")
            sibling = root / "common"
            sibling.mkdir()
            (sibling / "base.ini").write_text("include nested.ini\n")
            (sibling / "nested.ini").write_text("")
            (sibling / "input.txt").write_text("input")
            ini = scenario / "omnetpp.ini"
            ini.write_text("include ../common/base.ini\n")
            capture = "RecordedObservatoryUdp-0-observations.csv"
            (scenario / capture).write_text("old")
            script = (
                "from pathlib import Path\n"
                "assert Path('../common/input.txt').read_text() == 'input'\n"
                "assert Path('../common/nested.ini').exists()\n"
                f"assert not Path({capture!r}).exists()\n"
                f"Path({capture!r}).write_text('fresh')\n"
                "Path('../common/output.txt').write_text('sibling')\n"
                "raise SystemExit(3)\n"
            )
            result = execute_isolated([sys.executable, "-c", script], ini, root, root / "run", 10)
            self.assertEqual(result["status"], 3)
            self.assertEqual((root / "run/exports" / capture).read_text(), "fresh")
            self.assertEqual((root / "run/sibling-exports/common/output.txt").read_text(), "sibling")
            self.assertEqual((scenario / capture).read_text(), "old")
            self.assertFalse((sibling / "output.txt").exists())

    def test_declared_grid_input(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work) / "checkout"
            scenario = root / "scenario"
            scenario.mkdir(parents=True)
            ini = scenario / "omnetpp.ini"
            ini.write_text("# stage-file: ../depth.csv\n")
            (root / "depth.csv").write_text("12")
            command = [sys.executable, "-c", "from pathlib import Path; print(Path('../depth.csv').read_text())"]
            result = execute_isolated(command, ini, root, root / "local", 10)
            self.assertEqual(result["status"], 0)
            self.assertEqual((root / "local/simulation.log").read_text().strip(), "12")
            ini.write_text("# stage-file: ../../outside.csv\n")
            result = execute_isolated(command, ini, root, root / "escape", 10)
            self.assertEqual(result["status"], 1)
            self.assertIn("Cannot stage", (root / "escape/simulation.log").read_text())

    def test_missing_include_and_timeout(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            scenario = root / "scenario"
            scenario.mkdir()
            ini = scenario / "omnetpp.ini"
            ini.write_text("include missing.ini\n")
            command = [sys.executable, "-c", "raise SystemExit(0)"]
            result = execute_isolated(command, ini, root, root / "missing", 10)
            self.assertEqual(result["status"], 1)
            self.assertIn("missing.ini", (root / "missing/simulation.log").read_text())
            ini.write_text("")
            script = "from pathlib import Path; import time; Path('partial').write_text('data'); time.sleep(10)"
            result = execute_isolated([sys.executable, "-c", script], ini, root, root / "timeout", 1)
            self.assertEqual(result["status"], "timeout")
            self.assertEqual((root / "timeout/exports/partial").read_text(), "data")
            self.assertFalse((scenario / "partial").exists())


class CampaignExecutionTest(unittest.TestCase):
    def test_batch_membership_and_failure(self):
        import json
        from unittest.mock import patch
        from campaign import can_batch, simulate

        entry = dict(ini="showcases/acousticmodems/omnetpp.ini", config="Transition")
        self.assertTrue(can_batch(entry))
        self.assertFalse(can_batch(dict(entry, config="Unknown")))
        self.assertFalse(can_batch(dict(entry, ini="other/omnetpp.ini")))
        with tempfile.TemporaryDirectory() as work, patch("campaign.execute_isolated") as execute, \
                patch("campaign.result_metadata") as metadata:
            root = Path(work)
            group = [(dict(entry, run=i), ["ardora"], root / f"3-{i}") for i in range(3)]
            batch = root / "batch-3"
            batch.mkdir()
            execute.return_value = dict(status=0, elapsed_s=1.5)
            metadata.side_effect = [dict(config="Transition", run=0, seed=0),
                                    dict(config="Transition", run=1, seed=0), FileNotFoundError("missing log")]
            rows = simulate(group, 5, 300)
            execute.assert_called_once()
            command, _, _, directory, timeout = execute.call_args.args
            self.assertEqual((directory, timeout), (batch, 300))
            self.assertIn("--sim-time-limit=5s", command)
            self.assertEqual([r["directory"] for r in rows], ["3-0", "3-1", "3-2"])
            self.assertEqual([r["status"] for r in rows], [0, 1, 1])
            self.assertTrue(all(r["batch"] == "batch-3" and "elapsed_s" not in r for r in rows))
            self.assertEqual(json.loads((batch / "execution.json").read_text())["elapsed_s"], 1.5)

            execute.return_value = dict(status="timeout")
            rows = simulate(group, None, 300)
            self.assertTrue(all(r["status"] == "timeout" for r in rows))
            simulate(group[-1:], None, 10)
            command, _, _, directory, timeout = execute.call_args.args
            self.assertEqual((directory, timeout), (root / "3-2", 10))
            self.assertEqual(command[1:3], ["-r", "2"])


if __name__ == "__main__":
    unittest.main()
