# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a self-contained explorer strictly from archived observations."""
import json
from decisions import check
from reference import HERE, ROOT, read

audit=ROOT/"audit/ocean/viii"
cal=read(audit/"storm/exposure.csv")
series=read(audit/"development/events.csv")
scores=read(audit/"development/scores.csv")
rows=read(audit/"development/runs.csv")
cases = ["clear","blackout","relay","satellite","rescue"]
masks = {}
for m in range(16):
    events = [r for r in cal if int(r["mask"])==m]
    check([int(r["day"]) for r in events]==list(range(30)),"reference schedule")
    masks[m] = [int(r["minutes"]) if r["minutes"] else None for r in events]
calendar = [[int(r["slot"]),int(r["sector"])] for r in cal[:30]]
arms={}
for mode in cases:
    arm={}
    for point in ["local","gateway","shore"]:
        events=[r for r in series if r["point"]==point and r["mode"]==mode and r["field"]=="normal"]
        check([[int(r["slot"]),int(r["sector"])] for r in events]==calendar,"unmatched event")
        arm[point]=[int(r["delay"]) if r["delay"] else None for r in events]
    run,=(r for r in rows if r["field"]=="normal" and r["mode"]==mode)
    arm.update(fresh=round(int(run["fresh"])*100/(2048*72*30),2),rescue=int(run["rescue"]))
    arms[mode]=arm
detectors=[{k:r[k] for k in ("field","rule","events","hits","unmatched","p95","persistent")}
           for r in scores if r["point"]=="shore" and r["mode"]=="clear"]
check(len(detectors)==27,"missing detector series")
data=dict(masks=masks,calendar=calendar,arms=arms,detectors=detectors,trace=read(audit/"replay.csv"))
template=HERE/"doc/explorer.in"
template.with_suffix(".html").write_text(template.read_text().replace("/*DATA*/",json.dumps(data,separators=(",",":"))))
