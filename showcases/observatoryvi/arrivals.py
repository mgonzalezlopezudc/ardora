# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independently reduce moving BELLHOP arrivals and check seasonal snapshots."""
import csv
import hashlib
import json
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent
MOVING = HERE.parents[1]/"tests/module/data/acoustic-generated/moving"


def reduce_arrivals(path):
    lines = path.read_text().splitlines()
    rays = [list(map(float, s.split())) for s in lines[7:]]
    if len(rays) != int(lines[6]) or not rays or any(len(r) != 8 for r in rays):
        raise ValueError(f"incomplete arrivals {path}")
    return int(float(lines[1])), math.fsum(r[0]**2 for r in rays), min(r[2] for r in rays)


def check():
    playback = MOVING/"playback"
    mapping = json.loads((MOVING/"staging/mapping.json").read_text())["inputs"]
    manifest = json.loads((playback/"manifest.json").read_text())["sources"]
    hashes = {f["name"]: f["sha256"] for f in manifest}
    with (playback/"links.csv").open() as stream:
        links = list(csv.DictReader(stream))
    actual = {}
    for entry in mapping:
        path = playback/entry["file"]
        if hashlib.sha256(path.read_bytes()).hexdigest() != hashes[path.name]:
            raise ValueError("unrecognized moving arrival")
        frequency, power, delay = reduce_arrivals(path)
        key = entry["txId"], entry["rxId"], int(entry["timeS"]), frequency
        if key in actual or frequency != entry["frequencyHz"]:
            raise ValueError("invalid arrival identity")
        actual[key] = power, delay
    if len(actual) != 30 or len(links) != 30:
        raise ValueError("incomplete moving inventory")
    for row in links:
        key = row["tx_id"], row["rx_id"], int(row["time_s"]), int(row["frequency_hz"])
        power, delay = actual.pop(key)
        if not math.isclose(power, float(row["power_gain"]), rel_tol=1e-8) or abs(delay-float(row["delay_s"])) > 5.01e-10:
            raise ValueError(f"reduction mismatch {key}")
    folder = HERE/"environment"
    with (folder/"snapshots.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    if [int(r["index"]) for r in rows] != [0, 1, 2]:
        raise ValueError("snapshot inventory")
    header = (HERE.parents[1]/"src/ardora/applications/observatoryvi/Environment.h").read_text()
    for i, row in enumerate(rows):
        freq, power, delay = reduce_arrivals(folder/f"snapshot{i}.arr")
        if freq != 11520 or (power, delay) != (float(row["power_gain"]), float(row["first_delay_s"])):
            raise ValueError("snapshot mismatch")
        if str(power) not in header or str(delay) not in header:
            raise ValueError("campaign snapshot coefficients differ")
    print("30 moving propagation records and three seasonal snapshots verified")


if __name__ == "__main__":
    check()
