# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a network-free explorer from the archived evidence."""
import csv
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
AUDIT = HERE.parents[1]/"audit/ocean/vii"


def build():
    with (AUDIT/"trace.csv").open() as stream:
        rows = list(csv.reader(stream))[1:]
    frames = []
    for t in range(7200,7272):
        chunk = [r for r in rows if int(r[0])==t]
        if [int(r[1]) for r in chunk] != list(range(640,704)):
            raise ValueError(f"incomplete reference slot {t}")
        frames.append(dict(x=float(chunk[0][8]), y=float(chunk[0][9]),
                           sites=[[float(r[k]) for k in (3,5,6,7,11,12,13,14)] for r in chunk]))
    with (AUDIT/"attribution/lifecycle-events.csv").open() as stream:
        misses = [[r["event_id"],r["outcome"],int(r["samples"]),int(r["patch_receipts"]),
                   int(r["timely_patch_flags"]),int(r["too_old_on_delivery"])]
                  for r in csv.DictReader(stream) if r["outcome"]!="hit"]
    routes = []
    for i in range(4):
        suffix = "-dtn" if i==3 else ""
        with (AUDIT/f"gateway/receipts/AcousticSequence{suffix}.csv").open() as stream:
            edges = [r for r in csv.DictReader(stream)
                     if r["sequence"]==str(i) and r["event"] in ("sent","admission","handoff","receipt")]
        if [r["event"] for r in edges] != ["sent","admission","handoff","receipt"] or len({r["wire_hex"] for r in edges})!=1:
            raise ValueError("unmatched route")
        routes.append([int(r["time_ticks"])/1e12 for r in edges])
    with (AUDIT/"witnesses.csv").open() as stream:
        witness = list(csv.DictReader(stream))
    third = {}
    for name in ("paired", "validation"):
        group = [r for r in witness if r["scenario"]==name]
        if len(group)!=8:
            raise ValueError("incomplete witness block")
        third[name] = dict(hits=sum(int(r["triple"]) for r in group),
                           unmatched=sum(int(r["tripleOutside"])+int(r["tripleRepeat"]) for r in group),
                           later=sum(int(r["later"]) for r in group))
    summary = json.loads((AUDIT/"summary.json").read_text())
    if len(misses)!=795 or len(summary["paired"])!=10:
        raise ValueError("incomplete programme")
    data = json.dumps(dict(third=third,routes=routes,frames=frames,misses=misses,study=summary),separators=(",",":"))
    html = (HERE/"doc/explorer.in").read_text().replace("/*DATA*/",data)
    (HERE/"doc/explorer.html").write_text(html)


if __name__ == "__main__":
    build()
