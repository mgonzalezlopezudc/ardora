# SPDX-License-Identifier: LGPL-3.0-or-later
"""Boundary checks for the native-to-XI shore replay and its measurements."""
import csv
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from showcases.observatoryxii.run import SECOND, decisions, integral, packets, transmissions


class WarningTest(unittest.TestCase):
    def test_arrival_drives_decision(self):
        rows = [dict(site=i, high=True, receipt_ps=t * SECOND, bearer="ter")
                for i, t in ((9, 70), (10, 64), (17, 66))]
        self.assertAlmostEqual(decisions(rows), 70)
        rows[0]["high"] = False
        self.assertIsNone(decisions(rows))
        rows[0].update(high=True, receipt_ps=None)
        self.assertIsNone(decisions(rows))

    def test_distinct_sites_required(self):
        rows = [dict(site=i, high=True, receipt_ps=64 * SECOND, bearer="ter") for i in (9, 9, 10)]
        self.assertIsNone(decisions(rows))

    def test_power_and_transmission_windows(self):
        self.assertAlmostEqual(integral([(0, .1), (12, 0), (12, 1), (13, .1)]), 13.2)
        with self.assertRaises(ValueError):
            integral([(1, .1)])
        with self.assertRaises(ValueError):
            integral([(0, 0), (7, 1), (6, .1)])
        self.assertEqual(transmissions([(63, 1), (63, 2), (63.1768, 1), (63.1768, 0)]), [(63, 63.1768)])
        with self.assertRaises(ValueError):
            transmissions([(64, 2)])

    def test_changed_receipt_and_duplicate(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)
            # One delivered packet followed by two colliding offers.
            events = []
            def add(event, t, i="", wire="", bearer="", result="", mask=""):
                events.append([event, int(t * SECOND), -12, i, 0, bearer, 1, result, wire, mask])

            add("queue", 0)
            for i, t in ((42, 63), (43, 66), (44, 66.01)):
                wire = (struct.pack(">BIQQH", 1, i, 0, round(t * 1e9), 10) + f"HIGH{i:06}".encode()).hex()
                add("sent", t, i, wire, "acoustic")
                if i == 42:
                    add("admission", 63.5, i, wire)
                    add("handoff", 64, i, wire, "ter", mask=14)
                    add("receipt", 64.1, i, wire)
                    add("completion", 64.2, i, bearer="ter", result=0)
            for i in (42, 43, 44):
                add("sourceTotal", 123, i, result=1)
            add("sinkTotal", 123, result=1)
            add("finished", 123)
            def write(suffix, rows):
                with (path / f"Overlap{suffix}.csv").open("w") as stream:
                    writer = csv.writer(stream)
                    writer.writerow("event time_ticks scale_exp source_id sequence bearer request_id result wire_hex ready_mask".split())
                    writer.writerows(rows)

            other = [r.copy() for r in events if r[0] != "receipt"]
            other[-2][7] = 0
            write("-dtn", other)
            write("", events)
            self.assertEqual(packets(path, "Overlap")[0]["site"], 9)
            original = events[4].copy()
            events[4][8] = "00"
            write("", events)
            with self.assertRaisesRegex(ValueError, "bytes changed"):
                packets(path, "Overlap")
            events[4:5] = [original, original]
            events[-2][7] = 2
            write("", events)
            with self.assertRaisesRegex(ValueError, "shore receipts"):
                packets(path, "Overlap")


if __name__ == "__main__":
    unittest.main()
