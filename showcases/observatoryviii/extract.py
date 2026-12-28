# SPDX-License-Identifier: LGPL-3.0-or-later
"""Extract the first frame of the day-five sector-28 event in both storm runs."""
from pathlib import Path
import sys
from decisions import check, POINTS
from reference import digest, read, write


def extract(study, path):
    data=[]
    for arm,mode in enumerate(("relay","rescue")):
        folder=study/f"899-normal-{mode}"
        run,=(r for r in read(study/"runs.csv") if r["field"]=="normal" and r["mode"]==mode)
        check(digest(folder/"high.csv")==run["evidence"],"changed receipt trace")
        event=read(folder/"events.csv")[5]
        start=int(event["slot"])
        check(start==379 and event["sector"]=="28","different reference event")
        alarms={r["point"]:r for r in read(folder/"alarms.csv") if r["event"]=="5" and r["result"]=="hit"}
        for row in read(folder/"high.csv"):
            site=int(row["site"])
            if int(row["tick"])!=start or site//64!=28:
                continue
            point=row["endpoint"]
            alarm=alarms.get(point)
            member=bool(alarm and f"{site}@{start}" in alarm["members"].split())
            minute=int(row["minute"])-20*start
            check(0<=minute<=10 and int(row["route"])==(3 if point=="shore" else 4),"route changed")
            data.append(dict(arm=arm,point=POINTS.index(point),minute=minute,site=site,
                             selected=int(member),alarm=int(alarm["minute"])-20*start if alarm else -1))
        for p,a in alarms.items():
            group=[r for r in data if r["arm"]==arm and r["point"]==POINTS.index(p) and r["selected"]]
            check(len(group)==3 and max(r["minute"] for r in group)==int(a["minute"])-20*start,
                  "missing witness")
    check(not any(r["point"]==2 and r["arm"]==0 for r in data),"unexpected shore arrival")
    write(path,data)


if __name__=="__main__":
    extract(Path(sys.argv[1]),Path(sys.argv[2]))
