#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent checks for the recorded mission and the terrestrial fallback."""

import argparse
import csv
import json
from pathlib import Path

from check import campaign, case, require
from explorer import generate


def events(out, name):
    with (out / name / "Tour.events.csv").open() as stream:
        return list(csv.DictReader(stream))


def examine(rows):
    # A replay only learns the value at receipt. Never substitute a later
    # estimate or a retransmission for a missing historical cell.
    current = {}
    seen = set()
    receipts = [row for row in rows if row["event"] == "shore"]
    offset = 0
    fresh = 0
    offers = {(r["source"], r["target"]): r for r in rows if r["event"] == "offer"}
    for t in range(600, 86400, 1200):
        while offset < len(receipts) and float(receipts[offset]["seconds"]) <= t:
            row = receipts[offset]
            key = row["source"], row["target"]
            offer = offers[key]
            require(key not in seen and row["a"] == offer["a"], key)
            seen.add(key)
            stamp = float(offer["seconds"])
            require(stamp <= float(row["seconds"]), key)
            current[key[0]] = max(stamp, current.get(key[0], -1))
            offset += 1
        fresh += sum(t - stamp <= 14400 for stamp in current.values())
    return fresh


def replay(out, mode):
    fit = json.loads((out / "coefficients.json").read_text())
    manifest = [
        case("full-handover", 512, 720, 77, scenario="handover", vehicles=8),
        case("fixed-packet", scenario="nominal", policy="fixed-periodic", detailed=True),
        case("fixed-reduced", scenario="nominal", policy="fixed-periodic", fast=True, detailed=True) | fit,
    ]
    full, packet, reduced = campaign(out, mode, 1, "replay", manifest)
    require(full["reassembled"] and full["tx.vde"] > full["reassembled"] and full["active"] == 512, full["name"])
    histories = []
    for run in (packet, reduced):
        rows = events(out, run["name"])
        require(examine(rows) == run["fresh"], run["name"])
        # The offer trace also records residual energy in column b. It is
        # an output of the transport, and can differ after the first retry.
        histories.append(
            [
                (r["seconds"], r["source"], r["target"], r["a"]) if r["event"] == "offer" else r
                for r in rows
                if r["event"] in ("offer", "route")
            ]
        )
    require(histories[0] == histories[1], "Open-loop offers or trajectories differ")
    labels = [
        f"{p}-{s}"
        for s in (0, 7)
        for p in ("auction-threshold", "central-threshold", "fixed-periodic", "auction-energy")
    ]
    generate({name: out / name for name in [*labels, "blackout"]}, out / "explorer.html")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--mode", choices=("release", "debug"), required=True)
    p.add_argument("--output", type=Path, required=True, help="Existing study output with frozen coefficients")
    args = p.parse_args()
    replay(args.output.resolve(), args.mode)
