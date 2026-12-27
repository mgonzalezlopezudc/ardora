#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify two-stage clock acquisition, expiry, and discipline from the acoustic wire."""
import argparse
import json
from decimal import Decimal
from pathlib import Path
import re
import statistics
import subprocess

HERE = Path(__file__).resolve().parent


def require(test, detail):
    if not test:
        raise ValueError(detail)


def check(name, folder, mode):
    folder.mkdir()
    with (folder / "run.log").open("w") as stream:
        subprocess.run(["ardora", "--" + mode, "-u", "Cmdenv", "-f", "musync.ini",
                        "-c", name, "-r", "0", f"--result-dir={folder}"],
                       cwd=HERE, stdout=stream, stderr=subprocess.STDOUT, check=True)
    log = (folder / "run.log").read_text()
    require("Simulation time limit reached -- at t=84s" in log, folder)
    sca, = folder.glob("*.sca")
    stats = {(int(i)+1, k): float(v) for i, k, v in re.findall(
        r"^scalar OceanAccess\.peer\[(\d+)\]\.app\[0\] (\w+) (\S+)", sca.read_text(), re.M)}
    refs = {}
    responses = {}
    fits = []
    for line in log.splitlines():
        if line.startswith("OCEAN tx "):
            _, _, t, peer, kind, dst, key, b, c = line.split()
            node, target, request = int(peer), int(dst), int(key)
            if kind == "15":
                refs[node, request] = int(b) / 1e9
            elif kind == "17":
                fits.append((node, target, request >> 32, int(b), int(c)))
        if line.startswith("OCEAN rx "):
            _, _, t, peer, kind, src, dst, key, b, c = line.split()
            if kind == "16" and peer == dst == "1":
                responses.setdefault((int(src), int(key) >> 32), []).append(
                    (refs[1, int(key)], int(b)/1e9, int(c)/1e9, int(Decimal(t) * 1000000) / 1e6))
    # The reference clock truncates to 1 us ticks at the root. Reconstruct
    # both regressions there from logged transmissions and actual receive events.
    for node, target, epoch, slope, offset in fits:
        if node != 1:
            continue
        data = responses[target, epoch]
        x, y, z, w = zip(*data)
        rough, _ = statistics.linear_regression(x, y)
        corrected = [a + (d-a-(c-b)/rough)/2 for a, b, c, d in data]
        rate, intercept = statistics.linear_regression(corrected, y)
        signed = offset if offset < 2**63 else offset-2**64
        require(abs(rate - slope/1e12) < 2e-10 and abs(intercept-signed/1e9) < 2e-8, (name, data))
    failed = name in ("Sparse", "RejectFit")
    expected = 2 if name == "LostReference" else 3
    require(len(fits) == expected * (2 if failed else 3), name)
    require(stats[1, "rejectedFits"] == (3 if failed else 0), name)
    for i in (2, 3, 4):
        disabled = i == 3 and failed
        require(stats[i, "updates"] == (0 if disabled else expected), (name, i))
        require(stats[i, "expiries"] == (name == "LostReference"), (name, i))
        require(stats[i, "ready"] == (not disabled), (name, i))
        if not disabled:
            require(abs(stats[i, "errorAtStop"]) <= (0.0001 if name == "MovingCluster" else .000002), (name, i))
    if name == "MissingReply":
        require(all(len(responses[3, epoch]) == 4 for epoch in (1, 2, 3)), name)
    return {f"{i}.{key}": value for (i, key), value in stats.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", required=True, choices=("release", "debug"))
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    results = {case: check(case, out / case, args.mode) for case in
               ("Cluster", "MovingCluster", "LostReference", "MissingReply", "Sparse", "RejectFit")}
    (out / "results.json").write_text(json.dumps(results, indent=2, sort_keys=True, allow_nan=False) + "\n")


if __name__ == "__main__":
    main()
