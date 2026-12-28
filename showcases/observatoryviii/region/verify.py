#!/usr/bin/env python3
"""Compare a fresh run against the archive and reconstruct its evidence."""
import collections
import csv
import gzip
import hashlib
import json
import sys
from pathlib import Path
from study import CASES, SEEDS, summarize, validate

archive=Path(__file__).resolve().parents[3]/'audit/ocean/viii/region'
run=Path(sys.argv[1])
manifest=json.loads((run/'manifest.json').read_text())
if hashlib.sha256(Path(__file__).with_name('study.py').read_bytes()).hexdigest()!=manifest['source_sha256']:
    raise ValueError('study source hash mismatch')
names=list(manifest['files_sha256'])+['manifest.json','summary.json']
for name in names:
    if (run/name).read_bytes()!=(archive/name).read_bytes(): raise ValueError('archive mismatch: '+name)
    if name in manifest['files_sha256'] and hashlib.sha256((run/name).read_bytes()).hexdigest()!=manifest['files_sha256'][name]: raise ValueError('hash mismatch: '+name)
summaries=json.loads((run/'summary.json').read_text())
for seed in SEEDS:
    with gzip.open(run/f'offers-{seed}.csv.gz','rt',newline='') as f:
        rows=[tuple(map(int,row)) for row in list(csv.reader(f))[1:]]
    for name,(cross,shared) in CASES.items():
        with gzip.open(run/f'{seed}-{name}.csv.gz','rt',newline='') as f:
            entries=list(csv.reader(f))[1:]
        if len(entries)!=len(rows): raise ValueError('incorrect outcome row count')
        result={}
        for d,c,s,status,offered,delivered in entries:
            key=tuple(map(int,(d,c,s)))
            if key in result: raise ValueError('duplicate outcome identity')
            result[key]=[status,int(offered),int(delivered) if delivered else None]
        with (run/f'{seed}-{name}-contacts.csv').open(newline='') as f:
            contacts=[(int(e),int(d),int(c),int(g),m) for e,d,c,g,m in list(csv.reader(f))[1:]]
        with (run/f'{seed}-{name}-capacity.csv').open(newline='') as f:
            counts=collections.Counter({(int(e),tuple(map(int,ds.split())),m):int(n) for e,ds,m,n in list(csv.reader(f))[1:]})
        validate(rows,result,contacts,counts,shared)
        if summarize(rows,result)!=summaries[str(seed)][name]: raise ValueError('summary mismatch')
print('Archive bytes, source, identities, contacts, capacity and summaries verified for all seeds and cases')
