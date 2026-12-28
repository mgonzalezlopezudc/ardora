# SPDX-License-Identifier: LGPL-3.0-or-later
"""One fixed analysis after both complete annual campaigns pass verification."""
import argparse
import csv
import gzip
import io
import json
import math
from pathlib import Path
import shutil
import statistics
from decisions import check, POINTS, RULES
from reference import HERE, ROOT, SEEDS, previous, digest, read, write
from verify_warnings import verify


def interval(differences):
    check(len(differences)==40, "40 independent year pairs required")
    mean = statistics.mean(differences)
    sd = statistics.stdev(differences)
    half = 2.02269092003676*sd/math.sqrt(40) if sd else None
    return dict(mean=mean,stdev=sd,half=half,
                lower=mean-half if half else None,upper=mean+half if half else None)


def p95(delays):
    return sorted(delays)[math.ceil(.95*len(delays))-1] if delays else None


def check_manifest(folder):
    m = json.loads((folder/"manifest.json").read_text())
    check(digest(folder/"campaign")==m["binary"],"changed binary")
    for path,sha in m["sources"].items():
        check(digest(ROOT/path)==sha,"changed source "+path)


def check_energy(r):
    def total(*keys):
        return sum(float(r[k]) for k in keys)
    supply=total("initialJ","harvestJ","serviceJ")
    uses=total("radioJ","sensingJ","auxJ","idleJ","storedJ","spillJ","conversionJ")
    check(abs(uses-supply)<.001 and abs(total("errorJ"))<.001,"energy mismatch")
    check(total("samples")==total("admitted","waiting","sourceLost"),"sensor custody")
    check(0<=total("fresh")<=2048*72*365,"site exposure")


def compare(baseline, new, archive):
    # Both files are only written after all simulations have terminated.
    reference = read(baseline/"reference.csv")
    runs = read(new/"runs.csv")
    for rows in (reference,runs):
        check([int(r["seed"]) for r in rows]==SEEDS and all(r["days"]=="365" for r in rows),
              "incomplete or reordered panel")
    check_manifest(baseline)
    check_manifest(new)
    for name,value in json.loads((new/"analysis.json").read_text()).items():
        check(digest(HERE/name)==value,"changed policy code")
    scores = read(new/"scores.csv")
    traffic = read(new/"traffic.csv")
    recorded = read(new/"events.csv")
    check(len(scores)==9*len(SEEDS) and len(traffic)==5*len(SEEDS) and
          len(recorded)==3*365*len(SEEDS),"incomplete VIII files")
    pairs,all_lags = [],[]
    totals={p:dict(hits=0,unmatched=0,lags=[]) for p in ("P9",*POINTS)}
    for index,(a,b) in enumerate(zip(reference,runs)):
        seed=SEEDS[index]
        check(a["scenario"]=="control" and a["policy"]=="9" and a["sites"]=="2048" and
              b["mode"]=="clear" and b["field"]=="normal","wrong policy")
        old=baseline/f"{seed}-control"
        now=new/f"{seed}-normal-clear"
        for folder,row,c,h in ((old,a,"events","flags"),(now,b,"calendar","evidence")):
            check(digest(folder/"events.csv")==row[c] and digest(folder/"high.csv")==row[h],
                  "evidence digest")
            check_energy(row)
        previous.verify_totals(a)
        previous.reconstruct(old,a)
        dates=(old/"events.csv").read_text().splitlines()
        check((now/"events.csv").read_text().splitlines()==["day,slot,sector",*dates],"unmatched events")
        original=dict(tuple(map(int,line.split(","))) for line in (old/"hits.csv").read_text().splitlines())
        check(len(original)==int(a["hits"]),"reference delays")
        original={day:20*lag for day,lag in original.items()}
        endpoint=verify(now,365)
        check(set(endpoint)==set(POINTS),"unexpected endpoints")
        panel=scores[9*index:9*(index+1)]
        check([(r["point"],r["rule"]) for r in panel]==[(p,k) for p in POINTS for k in RULES]
              and all((int(r["seed"]),r["field"],r["mode"],r["events"])==
                      (seed,"normal","clear","365") for r in panel),"score identities")
        ledger=read(now/"traffic.csv")
        check(traffic[5*index:5*(index+1)]==
              [dict(seed=str(seed),field="normal",mode="clear",**r) for r in ledger],"traffic ledger")
        check(sum(int(r["sent"]) for r in ledger)==int(b["received"]) and
              sum(int(r["admitted"]) for r in ledger)==int(b["admitted"]) and
              all(int(r["admitted"])==sum(int(r[k]) for k in ("sent","expired","dropped","pending"))
                  for r in ledger),"gateway custody")
        for pi,point in enumerate(POINTS):
            lags,unmatched=endpoint[point]
            r=panel[3*pi+2]
            check(int(r["hits"])==len(lags) and int(r["unmatched"])==unmatched and
                  (int(r["p95"]) if r["p95"] else None)==p95(list(lags.values())),"independent score")
            for day,line in enumerate(dates):
                _,t,sector=map(int,line.split(","))
                event=recorded[365*(3*index+pi)+day]
                check(event==dict(seed=str(seed),field="normal",mode="clear",point=point,day=str(day),
                                  slot=str(t%72),sector=str(sector),delay=str(lags.get(day,""))),"event mismatch")
        endpoint["P9"]=(original,int(a["alerts"])-len(original))
        for point,(lags,unmatched) in endpoint.items():
            totals[point]["hits"]+=len(lags)
            totals[point]["unmatched"]+=unmatched
            totals[point]["lags"].extend(lags.values())
        for day,line in enumerate(dates):
            _,t,sector=map(int,line.split(","))
            all_lags.append(dict(seed=seed,day=day,slot=t%72,sector=sector,
                                 **{p:endpoint[p][0].get(day,"") for p in totals}))
        new_hits=len(endpoint["shore"][0])
        pairs.append(dict(seed=seed,p9Hits=len(original),viiiHits=new_hits,
                          deltaPoints=100*(new_hits-len(original))/365,
                          p9Unmatched=endpoint["P9"][1],viiiUnmatched=endpoint["shore"][1],
                          p9Calendar=a["events"],viiiCalendar=b["calendar"]))
    for point,t in totals.items():
        t["p95min"]=p95(t.pop("lags"))
        t["recallPercent"]=100*t["hits"]/(365*40)
    for point,rows in (("P9",reference),("shore",runs)):
        stats=totals[point]
        for k in ("visits","received","radioJ","sensingJ","auxJ","propulsionJ","extraPasses","off"):
            stats[k]=sum(float(r[k]) for r in rows)
        stats["freshPercent"]=100*sum(int(r["fresh"]) for r in rows)/(365*40*72*2048)
    totals["shore"]["rescueRecords"]=sum(int(r["rescue"]) for r in runs)
    totals["differencePoints"]=interval([r["deltaPoints"] for r in pairs])
    archive.mkdir(parents=True)
    for filename in ("runs.csv","traffic.csv","scores.csv","manifest.json","analysis.json"):
        shutil.copyfile(new/filename,archive/filename)
    shutil.copyfile(baseline/"reference.csv",archive/"reference.csv")
    shutil.copyfile(baseline/"manifest.json",archive/"reference-manifest.json")
    write(archive/"pairs.csv",pairs)
    buf=io.StringIO()
    writer=csv.DictWriter(buf,fieldnames=all_lags[0],lineterminator="\n")
    writer.writeheader()
    writer.writerows(all_lags)
    (archive/"latencies.csv.gz").write_bytes(gzip.compress(buf.getvalue().encode(),mtime=0))
    (archive/"summary.json").write_text(json.dumps(totals,indent=2)+"\n")
    print(json.dumps(totals,indent=2))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("baseline","new","archive"):
        parser.add_argument(name,type=Path)
    opt=parser.parse_args()
    compare(opt.baseline,opt.new,opt.archive)
