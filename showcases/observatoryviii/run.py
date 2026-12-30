# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a fresh VIII experiment, check each result and reconstruct all endpoint scores."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import json
from pathlib import Path
import subprocess
import sys
from decisions import check, POINTS, RULES, evaluate, read_evidence
from reference import HERE, SEEDS, build, read, write, digest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests"))
from ardora_jobs import add_jobs


def cases(which):
    if which=="annual":
        return [(seed,365,"normal","clear") for seed in SEEDS]
    if which=="short":
        return [(899,3,"normal",mode) for mode in ("clear","blackout","rescue")]
    modes = ("clear","blackout","relay","satellite","rescue")
    fields = ("thin","ragged","front","dual","offset","drift","interference","quiet")
    return [(899,30,"normal",mode) for mode in modes]+[(899,30,f,"clear") for f in fields]


def verify(row, traffic, days):
    def total(*keys):
        return sum(float(row[k]) for k in keys)
    supply = total("initialJ","harvestJ","serviceJ")
    uses = total("radioJ","sensingJ","auxJ","idleJ","storedJ","spillJ","conversionJ")
    check(abs(uses-supply)<.001 and abs(total("errorJ"))<.001 and
          abs(total("conversionJ")-.18*total("harvestJ"))<.001,"energy mismatch")
    check(total("samples")==total("admitted","waiting","sourceLost"),"sensor custody")
    check(total("duplicates")<=total("copies") and total("relaySuccess")<=total("relayAttempts"),
          "illegal retry counts")
    check(0<=total("fresh")<=2048*72*days,"freshness denominator")
    check([t["class"] for t in traffic]==list("01234"),"traffic classes")
    for record in traffic:
        check(all(int(v)>=0 for v in record.values()) and
              sum(int(record[k]) for k in ("sent","expired","dropped","pending"))==int(record["admitted"]),
              "gateway custody")
    for src,key in (("admitted","admitted"),("sent","received")):
        check(sum(int(r[src]) for r in traffic)==int(row[key]),"gateway totals")
    check(total("regularSatellite","rescue")<=total("received"),"satellite service")


def simulate(out,case):
    seed,days,field,mode = case
    folder = out/f"{seed}-{field}-{mode}"
    folder.mkdir()
    lines = subprocess.check_output([out/"campaign",*map(str,case),folder],text=True)
    row, = csv.DictReader(lines.splitlines())
    check(tuple(row[k] for k in ("seed","days","field","mode"))==tuple(map(str,case)),"case identity")
    traffic = read(folder/"traffic.csv")
    verify(row,traffic,days)
    events = [tuple(map(int,r.values())) for r in read(folder/"events.csv")]
    multiplicity = 0 if field=="quiet" else 2 if field=="dual" else 1
    check([d for d,t,s in events]==[i for i in range(days) for _ in range(multiplicity)]
          and all(0<=s<32 and t//72==d and 6<=t%72<=59 for d,t,s in events) and
          len({(d,s) for d,t,s in events})==len(events),"event schedule")
    evidence = read_evidence(folder/"high.csv",days*1440)
    check(len(evidence["shore"])==sum(int(t["sent"]) for t in traffic[:3]) and
          len(evidence["gateway"])==sum(int(t["admitted"]) for t in traffic[:3]),"high count")
    row.update(calendar=digest(folder/"events.csv"),evidence=digest(folder/"high.csv"))
    key=dict(seed=seed,field=field,mode=mode)
    scores,track,warnings=[],[],[]
    for point in POINTS:
        for rule in RULES:
            result,hits,log = evaluate(events,field,evidence[point],point,rule)
            scores.append(dict(**key,**result))
            if rule=="adaptive":
                warnings.extend(dict(**key,**item) for item in log)
                for idx,(day,t,sector) in enumerate(events):
                    track.append(dict(**key,point=point,day=day,slot=t%72,sector=sector,
                                      delay=hits.get(idx,"")))
    if warnings:
        write(folder/"alarms.csv",warnings)
    return row,[dict(**key,**r) for r in traffic],scores,track


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out",type=Path)
    parser.add_argument("--study",choices=("development","annual","short"),default="short")
    add_jobs(parser)
    parser.add_argument("--debug",action="store_true")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True)
    study = cases(args.study)
    build(out,HERE/"campaign.cc",args.debug)
    identity = {f:digest(HERE/f) for f in ("run.py","decisions.py","reference.py")}
    with ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda c:simulate(out,c),study))
    for f,h in identity.items():
        check(digest(HERE/f)==h,"analysis source changed")
    (out/"analysis.json").write_text(json.dumps(identity,indent=2)+"\n")
    check(len(results)==len(study),"missing cases")
    write(out/"runs.csv",[v[0] for v in results])
    for n,name in enumerate(("traffic","scores","events"),1):
        write(out/(name+".csv"),[r for v in results for r in v[n]])
    print("Verified",len(results),args.study,"cases")


if __name__=="__main__":
    main()
