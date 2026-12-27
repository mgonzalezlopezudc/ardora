# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exploratory third-witness check on frozen P9 high readings."""
import csv
from pathlib import Path
import sys
import run


def score(flags, events, witnesses):
    latest = [-100]*2048
    warned = [-100]*32
    lag = {}
    repeats = unsupported = 0
    for arrival, site, sample in flags:
        sector = site//64
        end = arrival+1
        if sample <= latest[site]:
            continue
        latest[site] = sample
        if end >= 365*72 or end-sample>2 or end-warned[sector]<6:
            continue
        peers = [j for j in run.rescore.NEIGHBORS[site] if end-latest[j]<=2]
        if len(peers)<witnesses-1:
            continue
        # Freeze the decision and witness list before consulting the patch.
        selected = [site]+peers[:witnesses-1]
        warned[sector] = end
        day = arrival//72
        onset, affected = events[day]
        def inside(i):
            phase = latest[i]-onset
            return 0<=phase<3 and 1<=i%8-phase<=4 and 2<=i//8%8<=5
        if affected!=sector or not 1<=end-onset<=12 or not any(map(inside,selected)):
            unsupported += 1
        elif day in lag:
            repeats += 1
        else:
            lag[day] = end-onset
    return lag, repeats, unsupported


def evaluate(folder, row):
    with (folder/"events.csv").open() as stream:
        events = {int(d):(int(t),int(s)) for d,t,s in csv.reader(stream)}
    if run.digest(folder/"high.csv")!=row["flags"] or run.digest(folder/"events.csv")!=row["events"]:
        raise ValueError("input mismatch")
    with (folder/"high.csv").open() as stream:
        flags = [tuple(map(int,r)) for r in csv.reader(stream)]
    first, repeat, unmatched = score(flags,events,2)
    with (folder/"hits.csv").open() as stream:
        recorded = [tuple(map(int, r)) for r in csv.reader(stream)]
    if (list(first.items()) != recorded or len(first)!=int(row["hits"]) or
            len(first)+repeat+unmatched!=int(row["alerts"])):
        raise ValueError("pair control")
    second, repeat3, unmatched3 = score(flags,events,3)
    delays = [20*(second[d]-first[d]) for d in first.keys() & second.keys() if second[d]>first[d]]
    return dict(seed=row["seed"], scenario=row["scenario"], pair=len(first), pairRepeat=repeat,
                pairOutside=unmatched, triple=len(second), tripleRepeat=repeat3, tripleOutside=unmatched3,
                gained=len(second.keys()-first.keys()), lost=len(first.keys()-second.keys()),
                later=len(delays), within20=sum(v==1 for v in second.values()),
                maxAddedMinutes=max(delays, default=0))


def main(root):
    with (root/"runs.csv").open() as stream:
        rows = [r for r in csv.DictReader(stream)
                if r["policy"]=="9" and r["scenario"] in ("paired","validation")]
    if [int(r["seed"]) for r in rows] != [*range(900,908),*range(1000,1008)]:
        raise ValueError("expected both sets of runs")
    data = [evaluate(root/f"{r['scenario']}-{r['seed']}-9-32", r) for r in rows]
    with (root/"witnesses.csv").open("w") as stream:
        writer = csv.DictWriter(stream, fieldnames=data[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(data)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
