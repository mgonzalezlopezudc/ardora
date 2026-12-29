# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check that the native evidence reader rejects plausible corruptions."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from observatoryx import compare, study


class StudyTest(unittest.TestCase):
    def test_completion(self):
        log = ("Assigned runID=PacketStudy-0-example\n"
               "Simulation time limit reached -- at t=2592000s, event #42\n"
               "Calling finish() at end of Run #0...\n")
        self.assertEqual(study.validate_runs(log, 1), ["PacketStudy-0-example"])
        for bad in (log + log, log.replace("2592000", "1200"), log.split("Calling")[0]):
            with self.assertRaisesRegex(ValueError, "incomplete"):
                study.validate_runs(bad, 1)

    def test_witness_identity_and_late_packet(self):
        # The second acquisition arrives before the first. Late evidence
        # cannot retroactively make the pair persistent.
        first = "received 25 0 1\nreceived 25 1 1\n"
        warning = "pair 25 pair 1 1 0 1\n"
        late = "received 30 0 0\nreceived 30 1 0\n"
        text = first + warning + late
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "shore.txt"
            path.write_text(text)
            _, warnings = study.read_trace(path)
            self.assertEqual(warnings["adaptive"], [])
            for bad in (text.replace("pair 1 1", "pair 1 0"),
                        text + "adaptive 30 persistent 1 0 0 0\n",
                        warning + first + late, first + late + warning):
                path.write_text(bad)
                with self.assertRaisesRegex(ValueError, "warning order or witness"):
                    study.read_trace(path)

    def test_recorded_zero_and_missing_scalar(self):
        # The silent sector still has a nonzero sensing budget.
        trial = study.Trial(899, study.ix.CONTROLS[2], "prompt")
        header = f"""run PacketStudy-2-example
attr configname PacketStudy
attr network {study.NETWORK}
attr runnumber 2
attr repetition 0
attr seedset 899
config sim-time-limit 2592000s
config warmup-period 0s
config **.scalar-recording true
config **.vector-recording false
par WarningSector allowanceUJ 9000
par WarningSector capacity 64
scalar WarningSector.sector offered 0
scalar WarningSector.sector denied 0
scalar WarningSector.sector radio_uJ 0
scalar WarningSector.gateway failed 0
scalar WarningSector.gateway dropped 0
"""
        with tempfile.TemporaryDirectory() as work:
            run = Path(work) / "2"
            run.mkdir()
            (run / "input.txt").touch()
            (run / "shore.txt").touch()
            sca = run / "run.sca"
            sca.write_text(header + "scalar WarningSector.shore received 0\n")
            row, _ = study.measure(run, trial, "PacketStudy-2-example")
            self.assertEqual(row["received"], 0)
            self.assertGreater(row["sensing_uJ"], 0)
            with self.assertRaisesRegex(ValueError, "identity"):
                study.measure(run, trial, "wrong-id")
            sca.write_text(header)
            with self.assertRaisesRegex(ValueError, "ledger"):
                study.measure(run, trial, "PacketStudy-2-example")

    def test_matched_events(self):
        rows = []
        for seed in study.ix.SEEDS:
            for case in study.ix.PANEL:
                row = dict.fromkeys(compare.MATCH, "0")
                row.update(seed=str(seed), case=case.name, events=str(study.ix.DAYS),
                           age30=0, age50=0, overtaken=0)
                for rule in study.decisions.RULES:
                    row[f"{rule}_delays"] = "5 " + "- " * 29
                    row[f"{rule}_hits"] = 1
                    row[f"{rule}_unmatched"] = 0
                    row[f"{rule}_errors"] = 29
                rows.append(row)
        shifted = [row.copy() for row in rows]
        shifted[0]["pair_delays"] = "- 5 " + "- " * 28
        result = next(compare.compare(rows, shifted))
        self.assertEqual((result["lost"], result["gained"], result["mean_error_change"]), (1, 1, 0))
        for bad in ("invalid " + "- " * 29, "241 " + "- " * 29, "5 6 " + "- " * 28):
            shifted[0]["pair_delays"] = bad
            with self.assertRaises(ValueError):
                list(compare.compare(rows, shifted))
        shifted[0]["pair_delays"] = "- 5 " + "- " * 28
        shifted[0]["pair_errors"] = 28
        with self.assertRaisesRegex(ValueError, "score counters"):
            list(compare.compare(rows, shifted))
        shifted[1]["radio_uJ"] = "1500"
        with self.assertRaisesRegex(ValueError, "Unpaired"):
            list(compare.compare(rows, shifted))

    def test_paired_channel_states(self):
        case = study.ix.PRIMARY
        high = tuple((frame, site) for frame in range(40) for site in range(4))
        prompt, variable = [list(study.Trial(899, case, t).workload(high))
                            for t in study.TIMING]
        for left, right in zip(prompt, variable, strict=True):
            self.assertEqual(left.split()[:3], right.split()[:3])
        self.assertEqual({line.split()[-1] for line in variable}, {"0", "25", "45"})
        for start in range(0, len(variable), 4):
            states = {tuple(line.split()[2:]) for line in variable[start:start + 4]}
            self.assertEqual(len(states), 1)


if __name__ == "__main__":
    unittest.main()
