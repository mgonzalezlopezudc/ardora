# SPDX-License-Identifier: LGPL-3.0-or-later
"""Post-analysis diagnostic for the only reference miss on the paired years."""
from pathlib import Path
import sys
from decisions import check, evaluate, read_evidence
from reference import digest, read, write


def inspect(baseline, new, archive):
    seed=2137
    day=122
    old=baseline/f"{seed}-control"
    now=new/f"{seed}-normal-clear"
    row,=(r for r in read(archive/"reference.csv") if int(r["seed"])==seed)
    updated,=(r for r in read(archive/"runs.csv") if int(r["seed"])==seed)
    check(digest(old/"high.csv")==row["flags"] and digest(now/"high.csv")==updated["evidence"],
          "receipt mismatch")
    events=[tuple(map(int,r.split(","))) for r in (old/"events.csv").read_text().splitlines()]
    check(events==[tuple(map(int,r.values())) for r in read(now/"events.csv")],"calendar mismatch")
    _,onset,sector=events[day]
    high=[tuple(map(int,r.split(","))) for r in (old/"high.csv").read_text().splitlines()]
    reference=[((t+1)*20,i,k,0) for t,i,k in high if t+1<365*72]
    current=read_evidence(now/"high.csv",365*1440)["shore"]
    evidence=[]
    for policy,stream in (("P9",reference),("VIII",current)):
        for action,rule in (("observed pair","pair"),("remove early receipt","pair"),("three sites","triple")):
            chosen=[r for r in stream if not(action=="remove early receipt" and
                    r[1]==sector*64+11 and r[2]==onset-2)]
            summary,matched,alarms=evaluate(events,"normal",chosen,"shore",rule)
            if policy=="P9" and action=="observed pair":
                check(summary["hits"]==int(row["hits"]) and len(alarms)==int(row["alerts"]),
                      "P9 replay changed")
            if action=="remove early receipt":
                check(len(stream)-len(chosen)==1,"intervention must remove exactly one receipt")
            for r in alarms:
                if r["sector"]==sector and abs(r["minute"]-20*onset)<=120:
                    evidence.append(dict(policy=policy,intervention=action,day=day,
                                         minuteFromOnset=r["minute"]-20*onset,
                                         result=r["result"],members=r["members"],
                                         dayHit=day in matched))
    write(archive/"cooldown.csv",evidence)


if __name__=="__main__":
    inspect(*map(Path,sys.argv[1:]))
