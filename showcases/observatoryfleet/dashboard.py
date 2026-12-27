#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a standalone, offline comparison from check.py --study trials.csv."""
import csv
import json
import math
from pathlib import Path
import sys

source, output = map(Path, sys.argv[1:])
rows = []
keys = {(p, n, s) for p in ("Periodic", "Adaptive", "Resilient") for n in (128, 256, 512) for s in range(8)}
fields = "detection delivery coverage age_h rmse_C completion depleted J_per_delivery".split()
with source.open() as stream:
    for row in csv.DictReader(stream):
        key = row["policy"], int(row["stations"]), int(row["seed"])
        keys.remove(key)
        values = {k: float(row[k]) for k in fields}
        if not all(map(math.isfinite, values.values())):
            raise ValueError(key)
        rows.append(dict(policy=key[0], stations=key[1], seed=key[2], **values))
if keys:
    raise ValueError(keys)
template = Path(__file__).with_name("dashboard.html.in").read_text()
output.write_text(template.replace("/*DATA*/", json.dumps(rows, separators=(",", ":"), allow_nan=False)))
