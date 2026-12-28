#!/usr/bin/env python3
"""Identified reduced regional workload. Pure Python; not a native simulation."""
import collections
import csv
import gzip
import hashlib
import json
import random
import sys
from pathlib import Path

DISTRICTS=16
COLLECTORS=32
SENSORS=64
EPOCHS=4
DRAIN=4
SLOTS=48
QUEUE=50
GATEWAY_CAP=300
SAT_CAP=100
SEEDS=(101,202,303)
CASES={'isolated':(False,False),'interference':(True,False),'shared':(False,True),'linked':(True,True)}

def offers(seed):
    rng=random.Random(seed)
    rows=[]
    for d in range(DISTRICTS):
        for c in range(COLLECTORS):
            for s in range(SENSORS):
                epoch=s % EPOCHS
                rows.append((d,c,s,epoch,rng.randrange(SLOTS)))
    return rows

def run(rows, cross, shared):
    # One queue per collector, durable across epochs. Distinct slots for sensor
    # reception and gateway/satellite backhaul eliminate self-overlap.
    queues={(d,c):collections.deque() for d in range(DISTRICTS) for c in range(COLLECTORS)}
    by_epoch=[[] for _ in range(EPOCHS)]
    for row in rows: by_epoch[row[3]].append(row)
    counts=collections.Counter(); result={}; contacts=[]
    for epoch in range(EPOCHS+DRAIN):
        batch=by_epoch[epoch] if epoch<EPOCHS else []
        occupied=collections.Counter((d,c,slot) for d,c,s,e,slot in batch)
        # A slot is an arrival time within the epoch. Sensor numbering
        # cannot determine priority when the shared backhaul fills.
        for d,c,s,e,slot in sorted(batch, key=lambda row: row[4]):
            key=(d,c,s); local=occupied[d,c,slot]>1
            neighbor=any(occupied.get((n,c,slot),0) for n in (d-1,d+1) if 0<=n<DISTRICTS)
            if local: result[key]=['local_collision',epoch,None]; continue
            if cross and neighbor: result[key]=['cross_collision',epoch,None]; continue
            q=queues[d,c]
            if len(q)>=QUEUE: result[key]=['queue_drop',epoch,None]; continue
            q.append(key); result[key]=['queued',epoch,None]
        # Gateway g serves districts 4g..4g+3. Independent controls give each
        # district the same gateway and satellite budget. Each contact visits
        # collectors round-robin, not per-packet arbitrary selection.
        groups=[list(range(g*4,g*4+4)) for g in range(4)] if shared else [[d] for d in range(DISTRICTS)]
        for districts in groups:
            gateway=districts[0]//4
            outage=(gateway==1 and epoch in (1,2))
            medium='satellite' if outage else 'gateway'
            capacity=SAT_CAP if outage else GATEWAY_CAP
            active=[(d,c) for d in districts for c in range(COLLECTORS)]
            # Rotate starting collector across epochs to avoid fixed identity priority.
            offset=(epoch*17)%len(active); active=active[offset:]+active[:offset]
            sent=0; participants=set()
            while sent<capacity:
                progress=False
                for dc in active:
                    if sent>=capacity: break
                    if queues[dc]:
                        key=queues[dc].popleft(); result[key][0]='delivered'; result[key][2]=epoch; sent+=1; participants.add(dc); progress=True
                if not progress: break
            for d,c in sorted(participants): contacts.append((epoch,d,c,gateway,medium))
            counts[(epoch,tuple(districts),medium)]=sent
    for q in queues.values():
        for key in q: result[key][0]='queued_end'
    return result,contacts,counts

def jain(values):
    total=sum(values); return total*total/(len(values)*sum(x*x for x in values)) if total else 0.

def summarize(rows,result):
    by=[]
    for d in range(DISTRICTS):
        keys=[(a,b,c) for a,b,c,e,s in rows if a==d]
        counts=collections.Counter(result[k][0] for k in keys)
        by.append({'district':d,'offered':len(keys),'delivered':counts['delivered'],'local_collision':counts['local_collision'],'cross_collision':counts['cross_collision'],'queue_drop':counts['queue_drop'],'queued_end':counts['queued_end']})
    return {'districts':by,'offered':len(rows),'delivered':sum(x['delivered'] for x in by),'fairness_jain':jain([x['delivered'] for x in by]), 'outcomes':dict(collections.Counter(v[0] for v in result.values()))}

def validate(rows, result, contacts, counts, shared, full=True):
    keys=[(d,c,s) for d,c,s,e,slot in rows]
    if len(keys)!=len(set(keys)): raise ValueError('duplicate sensor identity')
    if full and len(keys)!=DISTRICTS*COLLECTORS*SENSORS: raise ValueError('incomplete inventory')
    if set(keys)!=set(result): raise ValueError('outcome inventory mismatch')
    if any(not (0<=d<DISTRICTS and 0<=c<COLLECTORS and 0<=s<SENSORS and e==s%EPOCHS and 0<=slot<SLOTS) for d,c,s,e,slot in rows): raise ValueError('invalid offer')
    contact_set={(e,d,c) for e,d,c,g,m in contacts}
    if len(contacts)!=len(set(contacts)): raise ValueError('duplicate contact')
    for e,d,c,g,m in contacts:
        if g!=d//4 or m!=('satellite' if g==1 and e in (1,2) else 'gateway'): raise ValueError('invalid contact')
    reconstructed=collections.Counter()
    for d,c,s,e,slot in rows:
        status,offered,delivered=result[d,c,s]
        if offered!=e or status not in ('local_collision','cross_collision','queue_drop','queued_end','delivered'): raise ValueError('invalid outcome')
        if status=='delivered':
            if delivered is None or delivered<e or delivered>=EPOCHS+DRAIN or (delivered,d,c) not in contact_set: raise ValueError('delivery without contact')
            districts=tuple(range((d//4)*4,(d//4)*4+4)) if shared else (d,)
            medium='satellite' if d//4==1 and delivered in (1,2) else 'gateway'
            reconstructed[delivered,districts,medium]+=1
        elif delivered is not None: raise ValueError('delivery time for failed offer')
    if reconstructed != counts: raise ValueError('capacity accounting')
    for (epoch,districts,medium),n in counts.items():
        if n> (SAT_CAP if medium=='satellite' else GATEWAY_CAP): raise ValueError('capacity exceeded')
        if len(districts)!=(4 if shared else 1): raise ValueError('wrong sharing scope')
    return True

def main(path):
    out=Path(path); out.mkdir(parents=True,exist_ok=False)
    summaries={}; hashes={}
    # gzip mtime and filename fixed for byte-reproducible archives.
    for seed in SEEDS:
        rows=offers(seed); summaries[str(seed)]={}
        p=out/f'offers-{seed}.csv.gz'
        with p.open('wb') as raw:
            with gzip.GzipFile(filename='',mode='wb',fileobj=raw,mtime=0) as zipped:
                import io
                with io.TextIOWrapper(zipped,newline='') as f:
                    w=csv.writer(f,lineterminator='\n'); w.writerow(['district','collector','sensor','epoch','slot']); w.writerows(rows)
        hashes[p.name]=hashlib.sha256(p.read_bytes()).hexdigest()
        for name,(cross,shared) in CASES.items():
            result,contacts,counts=run(rows,cross,shared); validate(rows,result,contacts,counts,shared); summaries[str(seed)][name]=summarize(rows,result)
            p=out/f'{seed}-{name}.csv.gz'
            with p.open('wb') as raw:
                with gzip.GzipFile(filename='',mode='wb',fileobj=raw,mtime=0) as zipped:
                    import io
                    with io.TextIOWrapper(zipped,newline='') as f:
                        w=csv.writer(f,lineterminator='\n'); w.writerow(['district','collector','sensor','outcome','offer_epoch','delivery_epoch'])
                        for d,c,s,e,slot in rows: w.writerow((d,c,s,*result[d,c,s]))
            hashes[p.name]=hashlib.sha256(p.read_bytes()).hexdigest()
            p=out/f'{seed}-{name}-contacts.csv'
            with p.open('w',newline='') as f:
                w=csv.writer(f,lineterminator='\n'); w.writerow(['epoch','district','collector','gateway','medium']); w.writerows(contacts)
            hashes[p.name]=hashlib.sha256(p.read_bytes()).hexdigest()
            p=out/f'{seed}-{name}-capacity.csv'
            with p.open('w',newline='') as f:
                w=csv.writer(f,lineterminator='\n'); w.writerow(['epoch','districts','medium','delivered']); w.writerows((e,' '.join(map(str,ds)),medium,n) for (e,ds,medium),n in counts.items())
            hashes[p.name]=hashlib.sha256(p.read_bytes()).hexdigest()
    (out/'summary.json').write_text(json.dumps(summaries,indent=2,sort_keys=True)+'\n')
    (out/'manifest.json').write_text(json.dumps({'source_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'files_sha256':hashes,'seeds':SEEDS,'cases':CASES},indent=2,sort_keys=True)+'\n')
if __name__=='__main__': main(sys.argv[1])
