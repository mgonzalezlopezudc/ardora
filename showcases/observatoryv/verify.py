# SPDX-License-Identifier: LGPL-3.0-or-later
"""Rescore FIFO receipts independently of the campaign implementation."""
import csv
import json
import math
import sys
from pathlib import Path


def require(ok, message):
    if not ok:
        raise ValueError(message)


def inventory(rows, days, seeds):
    expected = [(s, p) for s in seeds for p in range(4)]
    require([(r["seed"], r["policy"]) for r in rows] == expected, "incomplete or reordered pairs")
    for r in rows:
        require(all(math.isfinite(x) and x >= 0 for x in r.values()), "invalid measurement")
        real = {"initial", "supply", "idle", "radio", "spill", "stored", "latency", "vehicleJ", "minimum"}
        require(all(v.is_integer() for k, v in r.items() if k not in real), "fractional count")
        require(max(r["secondary"], r["retries"]) <= r["attempts"] and
                max(r["duplicates"], r["alerts"]) <= r["receipts"] and
                r["fresh"] <= 12 * r["receipts"], "impossible counts")
        require(r["days"] == days and r["hits"] <= min(days, r["alerts"]), "event inventory")
        require(r["samples"] == r["receipts"] + r["expired"] + r["waiting"], "custody")
        require(r["attempts"] >= r["receipts"] + r["duplicates"], "replicas")
        require(r["fresh"] <= 1024 * 72 * days and r["offline"] <= 1024, "site denominator")
        require(r["minimum"] >= 20 - 1e-8, "fleet conflict")
        require(r["recoveries"] == (days - 1)//30, "failure recovery")
        require(abs(r["initial"] + r["supply"] - r["idle"] - r["radio"] - .002*r["samples"]
                    - r["spill"] - r["stored"]) < .001, "source energy")
        if r["policy"] != 3:
            require(r["secondary"] == r["duplicates"] == r["dispatches"] == 0, "fixed assignments")


def rescore(path, row):
    end = int(row["days"])*72
    latest, high, last = [-100]*1024, {}, [-100]*16
    hits = alerts = count = fresh = 0
    events, matched = {}, set()
    # Each delivery covers [arrival slot, acquisition + 12) on the score grid.
    # Count the union by charging only the extension past the previous interval.
    previous = (-1, -1)
    timeline = [[0, 0, 0, 0] for _ in range(end)]
    with path.open() as stream:
        for kind, a, b, c, d in csv.reader(stream):
            t, i, acquired, hot = map(int, (a, b, c, d))
            if kind == "E":
                require(t//72 == len(events) and 6 <= t%72 <= 59 and 0 <= i < 16
                        and 1 <= acquired <= 6 and 1 <= hot <= 6, "event forcing")
                events[t//72] = t, i, acquired, hot
                timeline[t][3] = i+1
                continue
            require(kind == "R" and previous < (t, i) and 0 <= i < 1024 and 0 <= acquired <= t < end
                    and t-acquired < 9 and acquired > latest[i] and hot in (0, 1), "receipt identity")
            require(t % 2160 not in (900, 901, 902), "receipt in outage")
            previous = t, i
            start, stop = min(end, max(t, latest[i]+12)), min(end, acquired+12)
            fresh += stop-start
            if start < end:
                timeline[start][0] += 1
            if stop < end:
                timeline[stop][0] -= 1
            latest[i] = acquired
            count += 1
            timeline[t][1] += 1
            if not hot:
                continue
            high[i] = acquired
            sector = i//64
            if t-acquired > 1 or t+1-last[sector] < 6 or t+1 >= end:
                continue
            adjacent = [j for j in range(sector*64, sector*64+64) if j != i
                        and abs(j%8-i%8) <= 1 and abs(j//8-i//8) <= 1 and high.get(j, -100) >= t-1]
            if not adjacent:
                continue
            alerts += 1
            last[sector] = t+1
            timeline[t][2] = sector + 1
            onset, area, x, y = events[t//72]
            if sector == area and onset not in matched and onset <= t < onset+12 and any(
                    onset <= high[k] < onset+3 and abs(k%8-x) <= 1 and abs(k//8%8-y) <= 1
                    for k in (i, min(adjacent))):
                hits += 1
                matched.add(onset)
    require(len(events) == row["days"], "event count")
    require((count, fresh, alerts, hits) == tuple(row[k] for k in ("receipts", "fresh", "alerts", "hits")),
            "independent score mismatch")
    running = 0
    for point in timeline:
        running += point[0]
        point[0] = running
    return timeline


def verify(out):
    manifest = json.loads((out/"manifest.json").read_text())
    with (out/"runs.csv").open() as stream:
        rows = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(stream)]
    inventory(rows, manifest["days"], manifest["seeds"])
    timeline = rescore(out/"observations.csv", rows[3])
    with (out/"timeline.csv").open("w") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["fresh", "receipts", "alert_sector_plus_one", "onset_sector_plus_one"])
        writer.writerows(timeline)
    print("Validated", len(rows), "deployments and independently reproduced the reference scores")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
