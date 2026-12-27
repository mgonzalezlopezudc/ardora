#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reconstruct scores and check complete paired blocks without using simulator code."""

import csv
import json
import math
import statistics
import sys
from collections import Counter
from pathlib import Path


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def close(x, y):
    require(math.isclose(x, y, abs_tol=1e-6, rel_tol=1e-10), (x, y))


def validate(row):
    x = row
    require(all(math.isfinite(v) and v >= 0 for v in x.values()), "invalid counter")
    require(x["tasks"] + x["emergencies"] + x["held"] == x["days"] * 64, "task accounting")
    require(x["received362"] + x["blocked362"] == x["eligible362"], "interruption balance")
    require(x["blocked362"] == x["outage"] * x["eligible362"], "interruption not enforced")
    if x["days"] == 90 and x["policy"] > 0:
        require(x["eligible362"] > 0, "empty backhaul control")
    require(x["clearance"] >= 2.3 - 1e-8, "clearance")
    require(x["receipts"] + x["serviceFailures"] == x["tx"] <= x["offers"] <= x["days"] * 4096, "custody")
    require(
        x["episodes"] == x["days"]
        and x["hits"] <= x["episodes"]
        and x["fresh"] <= 512 * 72 * x["days"]
        and x["offline"] <= 512,
        "score",
    )
    close(x["initial"] + x["generation"], x["final"] + x["load"] + x["spill"])
    close(6400, x["relayFinal"] + x["relayLoad"] + x["spillRelay"])
    close(1920000 + x["dc"], x["vehicleFinal"] + x["vehicleLoad"])
    close(x["dock"], x["dc"] + x["conversion"] + x["rejected"])


def reconstruct(path, row):
    initial = []
    episodes = []
    stamps = [None] * 512
    readings = Counter()
    warning = []
    sensors = vehicles = 0
    days = int(row["days"])
    with path.open() as stream:
        for kind, *values in csv.reader(stream):
            if kind == "I":
                require(int(values[0]) == len(initial), "site index")
                initial.append(float(values[1]))
            elif kind == "A":
                require(int(values[0]) == len(episodes), "onset order")
                episodes.append(int(values[1]))
            elif kind == "S":
                w, i, offer, tx = map(int, values[:4])
                require(w * 512 + i == sensors and 0 <= i < 512 and 0 <= tx <= offer <= 1, "instrument order")
                sensors += 1
                arrival, hot, stored, generated, load, spill = map(float, values[4:])
                close(initial[i] + generated, stored + load + spill)
                start = 10800 * w
                readings["offers"] += offer
                readings["tx"] += tx
                if arrival != -1:
                    require(tx and start <= arrival < start + 10800, "arrival outside contact")
                    readings["receipts"] += 1
                    if hot:
                        warning.append(arrival)
                for t in range(start + 600, start + 10800, 1200):
                    if 0 <= arrival <= t:
                        stamps[i] = start
                    if stamps[i] is not None and t - stamps[i] <= 14400:
                        readings["fresh"] += 1
                if w == days * 8 - 1:
                    readings["offline"] += stored < 0.0048
                    readings["final"] += stored
                    readings["generation"] += generated
                    readings["load"] += load
                    readings["spill"] += spill
            elif kind == "V":
                w, i, active, emergency = map(int, values[:4])
                require(w * 8 + i == vehicles and 0 <= i < 8, "vehicle order")
                vehicles += 1
                stored, supply, dc, load, loss, reject = map(float, values[4:])
                close(stored + load, 240000 + dc)
                close(supply, dc + loss + reject)
                require(12000 <= stored <= 240000, "vehicle reserve")
                readings["tasks"] += active - emergency
                if w == days * 8 - 1:
                    readings["dock"] += supply
                    readings["vehicleLoad"] += load
            else:
                raise ValueError("unknown trace record")
    require(
        (len(initial), len(episodes), sensors, vehicles) == (512, days, days * 4096, days * 64), "incomplete trace"
    )
    last = -7200
    for t in sorted(warning):
        if t - last < 7200:
            continue
        last = t
        readings["alerts"] += 1
        for onset in episodes:
            if onset <= t < onset + 14400:
                episodes.remove(onset)
                readings["hits"] += 1
                break
    for key in (
        "alerts",
        "hits",
        "fresh",
        "offers",
        "receipts",
        "offline",
        "tx",
        "tasks",
        "final",
        "generation",
        "load",
        "spill",
        "dock",
        "vehicleLoad",
    ):
        close(readings[key], row[key])


def mass(n, x, p):
    return math.comb(n, x) * p**x * (1 - p) ** (n - x)


def exact(n, x):
    def invert(k, tail):
        a, b = 0.0, 1.0
        for _ in range(60):
            mid = (a + b) / 2
            if sum(mass(n, j, mid) for j in range(k + 1)) > tail:
                a = mid
            else:
                b = mid
        return (a + b) / 2

    return (invert(x - 1, 0.975) if x else 0.0, invert(x, 0.025) if x < n else 1.0)


def infer(rows):
    n = len(rows) // 3
    radius = math.sqrt(2 * math.log(2 * 6 / 0.05) / n)
    intervals = [exact(n, x) for x in range(n + 1)]

    def coverage(p):
        return sum(mass(n, x, p) for x, (a, b) in enumerate(intervals) if a <= p <= b)

    minimum = min(coverage(i / 1000) for i in range(1001))
    require(minimum >= 0.95 - 1e-12 and intervals[0][1] > 0 and intervals[n][0] < 1, "outage coverage")
    # Two-point paired effects in {-1,+1}. Use a union bound for six
    # comparisons, allowing arbitrary correlation between outcomes.
    miss = max(
        sum(mass(n, x, p) for x in range(n + 1) if abs(2 * x / n - 2 * p) > radius) for p in (0.02, 0.1, 0.25, 0.5)
    )
    require(6 * miss <= 0.05, "family coverage")
    outages = 0
    for pos in range(0, len(rows), 3):
        triple = rows[pos : pos + 3]
        require(len({x["outage"] for x in triple}) == 1 and triple[0]["outage"] in (0, 1), "outage mismatch")
        outages += int(triple[0]["outage"])
    result = {
        "trials": n,
        "interruptions": outages,
        "outage95": intervals[outages],
        "coverageAtTwoPercent": coverage(0.02),
        "minimumGridCoverage": minimum,
        "familyMissBoundOnTestDistributions": 6 * miss,
        "contrasts": [],
    }
    for metric, denominator in [("fresh", 512 * 72 * 90), ("hits", 90), ("offline", 512)]:
        for p in (1, 2):
            diffs = [
                (a[metric] - b[metric]) / denominator for a, b in zip(rows[p::3], rows[p - 1 :: 3], strict=True)
            ]
            mean = statistics.mean(diffs)
            lo, hi = max(-1, mean - radius), min(1, mean + radius)
            result["contrasts"].append(
                {
                    "metric": metric,
                    "policy": p,
                    "minus": p - 1,
                    "mean": mean,
                    "low": lo,
                    "high": hi,
                    "direction": "higher" if lo > 0 else "lower" if hi < 0 else "unresolved",
                }
            )
    return result


def verify(out):
    manifest = json.loads((out / "manifest.json").read_text())
    days = manifest["days"]
    seeds = range(700, 730) if days == 90 else (699,)
    expected = [[seed, p] for seed in seeds for p in range(3)]
    with (out / "runs.csv").open() as stream:
        rows = [{k: float(v) for k, v in row.items()} for row in csv.DictReader(stream)]
    require(
        days in (3, 90) and expected == manifest["expected"] == [[r["seed"], r["policy"]] for r in rows],
        "missing paired blocks",
    )
    for row in rows:
        require(row["days"] == days, "horizon")
        validate(row)
    for field in ("final", "dock", "vehicleLoad", "tasks", "receipts", "clearance"):
        bad = rows[0].copy()
        bad[field] = bad[field] + 1 if field != "clearance" else 0
        try:
            validate(bad)
        except ValueError:
            continue
        raise ValueError("undetected mutation " + field)
    if days == 90:
        affected = [r for r in rows if r["outage"] and r["policy"] == 2]
        require([r["seed"] for r in affected] == [704], "indexed interruption moved")
        bad = affected[0].copy()
        bad["received362"] += 1
        bad["blocked362"] -= 1
        try:
            validate(bad)
        except ValueError:
            pass
        else:
            raise ValueError("unnoticed delivery through outage")
    reconstruct(out / "reference.csv", rows[2])
    if days == 90:
        require(
            any(r["sleep"] and r["secondary"] for r in rows if r["policy"] == 2),
            "no conservation or alternative path",
        )
        (out / "inference.json").write_text(json.dumps(infer(rows), indent=2, sort_keys=True) + "\n")
    print(f"Verified {len(rows)} deployments and independently reconstructed {days} days")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
