#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare a fresh run against the complete saved numerical evidence."""

import argparse
import csv
import json
import math
from pathlib import Path

from check import DESIGN, HERE, ROOT, require

ARCHIVE = ROOT / "audit/ocean/iii/evidence"
STAGES = ("controls", "scale", "fit", "development", "holdout", "replay")


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def close(a, b):
    if a == b:
        return True
    try:
        return math.isclose(float(a), float(b), rel_tol=1e-12, abs_tol=1e-12)
    except ValueError:
        return False


def compare(rows, expected):
    require(len(rows) == len(expected), "Incomplete table")
    for number, (row, ref) in enumerate(zip(rows, expected, strict=True), start=2):
        require(row.keys() == ref.keys(), ("Schema changed", number))
        for key, value in row.items():
            require(close(value, ref[key]), (number, key, value, ref[key]))


def verify(out, archive):
    count = 0
    for stage in STAGES:
        file = stage + ".expected.json"
        expected = json.loads((archive / file).read_text())
        require(json.loads((out / file).read_text()) == expected, file)
        names = [p["name"] for p in expected]
        require(len(set(names)) == len(names), stage)
        rows = read(out / (stage + ".csv"))
        require([r["name"] for r in rows] == names, stage)
        compare(rows, read(archive / (stage + ".csv")))
        cost = read(out / (stage + ".cost.csv"))
        require([r["name"] for r in cost] == names, stage)
        for row in cost:
            for key, limit in DESIGN["budgets"].items():
                require(0 < float(row[key]) <= limit, (row["name"], key))
        count += len(rows)
    for name in ("coefficients.json", "precision.json", "coverage.json"):
        require(json.loads((out / name).read_text()) == json.loads((archive / name).read_text()), name)
    compare(read(out / "intervals.csv"), read(archive / "intervals.csv"))
    require((out / "path/results.json").read_bytes() == (archive / "path.json").read_bytes(), "Path divergence")
    require(
        (out / "explorer.html").read_bytes() == (HERE / "doc/explorer.html").read_bytes(), "Explorer divergence"
    )
    print(f"Verified {count} deployments, 13 packet paths, all intervals and the offline explorer")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    verify(parser.parse_args().output, ARCHIVE)
