# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent station, timing and value checks for the oxygen gateway."""
import csv
import json
from pathlib import Path
import struct
import tempfile
import unittest

from quality import STATIONS, process


def reading(i, value, arrival=None, source=1, unit=2):
    # Independently assemble network fields. Record numbers deliberately
    # differ from the sensor acquisition indices.
    data = (b"\x01" + source.to_bytes(4, "big") + (100 + i).to_bytes(8, "big")
            + (i * 10**9).to_bytes(8, "big") + bytes([0, 18, 1, unit])
            + i.to_bytes(8, "big") + struct.pack(">d", value))
    return ["ingress0", "", i if arrival is None else arrival, data.hex(), ""]


class OxygenQuality(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def evaluate(self, records, stations=STATIONS):
        capture = self.root / "observations.csv"
        with capture.open("w", newline="") as stream:
            csv.writer(stream).writerows([["kind", "origin", "timeSeconds", "recordHex", "total"], *records])
        output = self.root / "flags.csv"
        result = process(capture, output, stations)
        with output.open(newline="") as stream:
            written = list(csv.DictReader(stream))
        self.assertEqual(len(result), 123)
        self.assertEqual(written, [{key: str(v) for key, v in row.items()} for row in result])
        return result

    def test_station_identity_and_flat_history(self):
        rows = self.evaluate([reading(i, 0 if s == 2 else 8, source=s)
                              for i in range(41) for s in (1, 2, 3)])
        self.assertEqual([r["flat"] for r in rows[:6]], [2, 2, 3, 3, 4, 4])
        self.assertEqual([r["flat"] for r in rows[41:47]], [2, 2, 3, 3, 3, 3])
        self.assertEqual(rows[-1]["uniqueId"], "urn:ardora:livingocean:oxygen:3")
        self.assertEqual(rows[-1]["recordSequence"], 140)
        self.assertEqual(rows[-1]["sampleSequence"], 40)
        self.assertTrue(all(r["gap"] == 1 for r in rows))

    def test_spike_and_threshold_ties(self):
        for value, expected in [(10, 1), (10.5, 3), (11, 1), (12, 4), (4, 4)]:
            pulse = reading(10, value)
            rows = self.evaluate([reading(9, 8), pulse, reading(11, 8)])
            self.assertEqual(rows[10]["spike"], expected)
            self.assertEqual(rows[10]["recordHex"], pulse[3])

    def test_gap_is_independent_of_source_and_shore(self):
        records = [reading(i, 8) for i in range(9, 14) if i != 10]
        rows = self.evaluate(records)
        for kind in ("sent", "received", "egress0"):
            self.assertEqual(rows, self.evaluate(records + [[kind, *reading(10, 4)[1:]]]))
        self.assertEqual(rows[10]["status"], "missing")
        self.assertEqual((rows[10]["gap"], rows[10]["spike"], rows[10]["flat"]), (4, 9, 9))
        self.assertEqual((rows[9]["spike"], rows[11]["spike"]), (2, 2))
        self.assertEqual([r["flat"] for r in rows[11:14]], [2, 2, 3])

    def test_reorder_and_deadline(self):
        for arrival, status in [("11.999999999", "present"), ("12", "present"), ("12.000000001", "late")]:
            pulse = reading(10, 4, arrival)
            rows = self.evaluate([reading(9, 8), reading(11, 8), pulse])
            self.assertEqual(rows[10]["status"], status)
            self.assertEqual(rows[10]["recordHex"], pulse[3])
            self.assertEqual(rows[10]["spike"], 4 if status == "present" else 9)

    def test_invalid_records(self):
        truncated = reading(1, 8)
        truncated[3] = truncated[3][:-2]
        for rows in [[truncated], [reading(1, 8, unit=1)], [reading(1, 8, source=4)],
                     [reading(1, float("nan"))], [reading(1, -0.0)], [reading(1, 8, 0)],
                     [reading(1, 8)] * 2, [reading(2, 8), reading(1, 8)]]:
            with self.assertRaises(ValueError):
                self.evaluate(rows)

    def test_bad_station_or_policy(self):
        for key in ["duplicate", "units", "threshold"]:
            config = json.loads(STATIONS.read_text())
            sensor = config["sites"][0]["sensor"]
            if key == "duplicate":
                sensor["uniqueId"] = config["sites"][1]["sensor"]["uniqueId"]
            elif key == "units":
                sensor["outputs"][0]["uom"]["code"] = "Cel"
            else:
                config["sitePolicy"]["spikeFailMgL"] = 1
            path = self.root / "invalid.json"
            path.write_text(json.dumps(config))
            with self.assertRaises(ValueError):
                self.evaluate([], path)


if __name__ == "__main__":
    unittest.main()
