# SPDX-License-Identifier: LGPL-3.0-or-later
"""Validate the complete annual design and compute paired deployment contrasts."""
import csv
import json
import math
from pathlib import Path
import statistics
import sys
import run


def require(condition, note):
    if not condition:
        raise ValueError(note)


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def verify_totals(row):
    require(all(math.isfinite(float(v)) and float(v)>=0 for k,v in row.items()
                if k not in ("scenario", "events", "flags", "errorJ")), "invalid count or energy")
    def total(*keys):
        return sum(float(row[k]) for k in keys)
    require(total("samples") == total("sourceLost", "waiting", "admitted"), "source custody")
    require(total("admitted") == total("received", "dropped", "pending", "expired"), "gateway custody")
    require(total("hits") <= min(total("days"), total("alerts")), "invalid detection")
    require(max(total("fresh"),total("off")) <= total("days")*72*total("sites"), "coverage")
    supply = total("initialJ","harvestJ","serviceJ")
    used = total("radioJ","sensingJ","auxJ","idleJ","storedJ","spillJ","conversionJ")
    require(abs(supply-used)<.001 and abs(float(row["errorJ"]))<.001, "sensor energy")
    require(abs(.18*total("harvestJ")-total("conversionJ"))<.001, "conversion loss")


def reconstruct(folder, row):
    # Rebuild the first credited warning day and time without reading C++ hit counters.
    events = [tuple(map(int, line.split(","))) for line in (folder/"events.csv").read_text().splitlines()]
    require(len(events)==int(row["days"]) and all(d==i for i,(d,_,_) in enumerate(events)), "calendar")
    last = [-100]*32
    flags = [{} for _ in last]
    hits = {}
    warnings = 0
    with (folder/"high.csv").open() as stream:
        for line in stream:
            arrival, site, sample = map(int,line.split(","))
            end = arrival+1
            sector, local = divmod(site,64)
            group = flags[sector]
            if sample <= group.get(local,-1):
                continue
            group[local] = sample
            if end>=72*len(events) or end-sample>2 or end-last[sector]<6:
                continue
            y,x = divmod(local,8)
            eligible = [k for k,t in group.items() if k != local and t>=end-2 and
                        abs(k%8-x)<=1 and abs(k//8-y)<=1]
            if not eligible:
                continue
            warnings += 1
            last[sector] = end
            day,onset,affected = events[arrival//72]
            if affected!=sector or day in hits or not 1<=end-onset<=12:
                continue
            for witness in (local,min(eligible)):
                phase = group[witness]-onset
                if 0<=phase<3 and 2<=witness//8<=5 and 1<=witness%8-phase<=4:
                    hits[day] = end-onset
    observed = [tuple(map(int, line.split(","))) for line in (folder/"hits.csv").read_text().splitlines()]
    require(list(hits.items())==observed and len(hits)==int(row["hits"]) and warnings==int(row["alerts"]),
            f"warning/latency disagreement in {folder}")
    return list(hits.values())


def summarize(rows, latency):
    def total(k):
        return sum(float(row[k]) for row in rows)
    checks = sum(int(r["days"])*72*int(r["sites"]) for r in rows)
    n = len(rows)
    delays = sorted(lag*20 for row in rows for lag in latency[id(row)])
    return dict(years=n, events=int(total("days")), hits=int(total("hits")),
                recall=100*total("hits")/total("days"), unmatched=int(total("alerts")-total("hits")),
                fresh=100*total("fresh")/checks, powerless=100*total("off")/checks,
                visits=total("visits")/n, radioKJ=total("radioJ")/1000/n,
                sensingKJ=total("sensingJ")/1000/n, extraPasses=total("extraPasses")/n,
                expired=int(total("expired")), p95min=delays[math.ceil(.95*len(delays))-1] if delays else None)


def paired(rows):
    a,b = [[r for r in rows if int(r["policy"])==p] for p in (1,9)]
    require(len(a)==len(b)==8 and all(x["seed"]==y["seed"] and x["events"]==y["events"]
                                       for x,y in zip(a,b)), "incomplete pairs")
    diff = [(int(y["hits"])-int(x["hits"]))*100/365 for x,y in zip(a,b)]
    return dict(mean=statistics.mean(diff),half=2.36462425159*statistics.stdev(diff)/math.sqrt(8),values=diff)


def main(root):
    rows = read(root/"runs.csv")
    hist = read(root/"latency.csv")
    expected = run.cases(True)
    require(len(rows)==len(hist)==len(expected),"incomplete campaign")
    latency = {}
    exposures = {}
    for case,row,h in zip(expected, rows, hist):
        seed,policy,days,sectors,width,name = case
        keys = ("scenario","seed","policy","sites")
        require(all(row[k]==h[k] for k in keys),"latency identity")
        require([row[k] for k in (*keys,"days","vehicles")]==list(map(str,(name,seed,policy,sectors*width,days,sectors))),"run identity")
        verify_totals(row)
        folder = root/f"{name}-{seed}-{policy}-{sectors}"
        for file,key in (("events.csv","events"),("high.csv","flags")):
            require(run.digest(folder/file)==row[key],"changed "+file)
        require(exposures.setdefault((seed,days), row["events"])==row["events"],"changed event exposure")
        latency[id(row)] = reconstruct(folder,row)
        require(all(latency[id(row)].count(i)==int(h[f"slots{i*20}"]) for i in range(1,5)), "latency bins")
    results = {}
    for name in ("paired","validation"):
        group = [r for r in rows if r["scenario"]==name]
        results[name] = {p:summarize([r for r in group if int(r["policy"])==p],latency)
                         for p in sorted({int(r["policy"]) for r in group})}
        results[name+"_difference"] = paired(group)
    districts = [r for r in rows if r["scenario"]=="district"]
    results["scale"] = {n*2048:summarize(districts[:n],latency) for n in (4,16)}
    (root/"summary.json").write_text(json.dumps(results,indent=2)+"\n")
    print("Verified",len(rows),"runs and every warning latency")
    print(results["validation_difference"])


if __name__ == "__main__":
    main(Path(sys.argv[1]))
