# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent Observatory VI inventory, conservation and stopping checks."""
import csv
import hashlib
import json
import math
import unittest
from pathlib import Path

DATA = Path(__file__).resolve().parents[2] / "audit/ocean/vi"


def read_rows(name):
    with (DATA/name).open() as stream:
        return list(csv.DictReader(stream))


def validate(rows, blocks, looks):
    def require(ok):
        if not ok:
            raise ValueError("inconsistent Observatory VI evidence")

    require(len(rows) in (24, 48, 96))
    n = len(rows)//3
    require(len(blocks) == 365*len(rows))
    expected = [k for k in (8, 16, 32) if k <= n]
    require([look["n"] for look in looks] == expected)
    for i, row in enumerate(rows):
        seed, policy = 900+i//3, i%3
        require((int(row["seed"]), int(row["policy"]), int(row["days"])) == (seed, policy, 365))
        days = blocks[i*365:(i+1)*365]
        for j, entry in enumerate(days):
            require((int(entry["seed"]), int(entry["policy"]), int(entry["day"])) == (seed, policy, j))
            require(0 <= int(entry["hits"]) <= 1 and int(entry["alerts"]) >= int(entry["hits"]))
            require(all(0 <= int(entry[k]) <= 2048*72 for k in ("powerless", "fresh")))
        for key in ("fresh", "powerless", "alerts", "hits", "shore"):
            total = sum(int(d[key]) for d in days)
            require(total == (int(row["vdes"])+int(row["satellite"]) if key == "shore" else int(row[key])))
        require(int(row["samples"]) == sum(int(row[k]) for k in ("waiting", "lost", "collected")))
        require(int(row["collected"]) == sum(int(row[k]) for k in ("vdes", "satellite", "expired", "pending", "dropped")))
        require(int(row["collected"]) == sum(int(row[k+"OK"]) for k in ("acoustic", "optical", "magnetic")))
        supply = sum(float(row[k]) for k in ("initial", "generated", "service"))
        use = sum(float(row[k]) for k in ("idle", "stored", "spill", "conversion", "radio"))
        require(abs(supply-use-.002*int(row["samples"])) < 1e-4)
        require(abs(float(days[-1]["meanJ"])*2048-float(row["stored"])) < .11)

    for look in looks:
        k = look["n"]
        t = {8: 3.635807422, 16: 3.036283223, 32: 2.818308157}[k]
        precise = True
        require(len(look["intervals"]) == 2)
        for policy, interval in enumerate(look["intervals"], 1):
            delta = [int(rows[j+policy]["hits"])-int(rows[j+policy-1]["hits"]) for j in range(0, 3*k, 3)]
            mean = sum(delta)/k
            variance = (sum(x*x for x in delta)-k*mean**2)/(k-1)
            half = t*math.sqrt(variance/k)/365
            require(abs(interval["mean"]-mean/365) < 1e-10 and abs(interval["half"]-half) < 1e-9)
            precise = precise and 0 < half <= .02
        require(look["precision"] == precise and (precise or k == 32) == (k == n))


class ObservatoryVI(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows = read_rows("runs.csv")
        cls.blocks = read_rows("blocks.csv")
        cls.looks = json.loads((DATA/"inference.json").read_text())

    def test_inventory(self):
        validate(self.rows, self.blocks, self.looks)
        self.assertEqual(self.blocks[:1095], read_rows("daily.csv"))
        hashes = json.loads((DATA/"hashes.json").read_text())
        self.assertEqual(len(hashes), len(self.rows))
        self.assertEqual(hashes["900-2"]["track.csv"], hashlib.sha256((DATA/"track.csv").read_bytes()).hexdigest())
        for row in self.rows:
            seed = row["seed"]
            self.assertEqual(hashes[seed+"-0"]["events.csv"], hashes[seed+"-"+row["policy"]]["events.csv"])

    def test_mutations(self):
        for key in ("hits", "radio", "vdes", "collected", "magneticOK"):
            changed = [*self.rows[:-1], {**self.rows[-1], key: "99999999"}]
            with self.subTest(key=key), self.assertRaises(ValueError):
                validate(changed, self.blocks, self.looks)
        with self.assertRaises(ValueError):
            validate(self.rows[:-1], self.blocks, self.looks)
        with self.assertRaises(ValueError):
            validate(self.rows, [*self.blocks[:-1], dict(self.blocks[-1], day=999)], self.looks)
        with self.assertRaises(ValueError):
            validate(self.rows, self.blocks, [dict(self.looks[0], precision=False)])
