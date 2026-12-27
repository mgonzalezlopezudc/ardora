# SPDX-License-Identifier: LGPL-3.0-or-later
"""Playback of time-ordered high evidence. Decisions have no access to the field."""
from collections import defaultdict
import csv
from math import ceil

POINTS = ("local","gateway","shore")
RULES = ("pair","triple","adaptive")
PEERS = [[j for j in range((i//64)*64,(i//64+1)*64)
          if j!=i and abs(i%8-j%8)<=1 and abs(i//8-j//8)<=1] for i in range(2048)]


def check(ok, text):
    if not ok:
        raise ValueError(text)


def read_evidence(path, horizon):
    by_point = {p:[] for p in POINTS}
    ingress = {}
    seen = set()
    with path.open() as stream:
        lines = csv.reader(stream)
        check(next(lines)==["endpoint","minute","site","tick","route","traffic"], "invalid columns")
        for p,*values in lines:
            now,site,tick,path_id,traffic = map(int,values)
            group = by_point[p]
            key = (site,tick)
            age = now-20*tick
            check(0<=site<2048 and 0<=tick and now<horizon and 0<=traffic<3, "invalid evidence")
            check(not group or now>=group[-1][0], "arrival out of order")
            check((p,key) not in seen, "duplicate evidence")
            seen.add((p,key))
            if p=="local":
                check(age in (3,23) and 1<=path_id<=4, "impossible acquisition")
                ingress[key] = (now,path_id,traffic)
            elif p=="gateway":
                check(ingress.get(key)==(now-1,path_id,traffic), "changed identity or route")
            else:
                check(("gateway",key) in seen and ingress[key][0]+2<=now and
                      traffic==ingress[key][2] and 1<=path_id<=3 and age<=(5,15,30)[traffic],
                      "impossible shore path or expired traffic")
            group.append((now,site,tick,path_id))
    check(len(by_point["local"])==len(by_point["gateway"]), "missing gateway transfer")
    return by_point


def decide(records, rule):
    check(rule in RULES, "unknown rule")
    latest = [-100]*2048
    persistent = [False]*2048
    last = [-120]*32
    for now,i,tick,route in records:
        if tick<=latest[i]:
            continue
        persistent[i] = latest[i]==tick-1
        latest[i] = tick
        if now-tick*20>40 or now-last[i//64]<120:
            continue
        peers = [j for j in PEERS[i] if now-20*latest[j]<=40]
        if not peers:
            continue
        if rule=="pair":
            selected,reason = [i,peers[0]],"pair"
        elif len(peers)>=2:
            selected,reason = [i,*peers[:2]],"triple"
        elif (rule=="adaptive" and persistent[i] and persistent[peers[0]] and
              latest[peers[0]]==tick and now-20*(tick-1)<=40):
            selected,reason = [i,peers[0]],"persistent"
        else:
            continue
        last[i//64] = now
        yield now,reason,[(j,latest[j]) for j in selected],route


def inside(kind, site, phase):
    if phase not in (0,1,2):
        return False
    x,y = site%8, site//8%8
    if kind=="front":
        return x==1+phase+y//2
    if kind=="thin":
        return x==2+phase and y in (3,4)
    if kind=="ragged" and (x-1-phase+2*y)%3==0:
        return False
    return 1+phase<=x<=4+phase and 2<=y<=5


def evaluate(events, kind, evidence, point, rule):
    by_sector = defaultdict(list)
    for index,(day,slot,sector) in enumerate(events):
        by_sector[sector].append((index,slot))
    matched = {}
    warnings = []
    for now,reason,members,route in decide(evidence,rule):
        sector=members[0][0]//64
        event = next((idx for idx,t in by_sector[sector] if 0<now-t*20<=240 and
                     any(inside(kind,site,stamp-t) for site,stamp in members)),None)
        status = "outside" if event is None else "repeat" if event in matched else "hit"
        if status=="hit":
            matched[event]=now-events[event][1]*20
        warnings.append(dict(point=point,rule=rule,minute=now,sector=sector,reason=reason,
                             members=" ".join(f"{i}@{t}" for i,t in members),triggerRoute=route,
                             result=status,event=event))
    lag=sorted(matched.values())
    summary = dict(point=point,rule=rule,events=len(events),hits=len(matched),
                   unmatched=len(warnings)-len(matched),
                   repeats=sum(r["result"]=="repeat" for r in warnings),
                   persistent=sum(r["reason"]=="persistent" for r in warnings),
                   p95=lag[ceil(.95*len(lag))-1] if lag else "")
    return summary,matched,warnings
