#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Measure 24 periodic offers over a 900 s contact on Tone and TDMA."""
import argparse
import concurrent.futures
import csv
import json
from pathlib import Path
import subprocess
import sys
import benchmark

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests"))
from ardora_jobs import add_jobs


p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--library-dir', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--mode', choices=('release', 'debug'), default='release')
add_jobs(p)
a = p.parse_args()
out = a.output.resolve(); out.mkdir(parents=True, exist_ok=True)
if any(out.iterdir()): p.error('output directory must be empty')
benchmark.HORIZON = 900.0


def run(item):
    profile, seed = item
    target = out / f'{profile}-{seed}'; target.mkdir()
    cmd = [str(benchmark.ROOT/'bin/ardora'), '--'+a.mode, '-l', str(a.library_dir.resolve()/'ObviiMac'),
           '-u', 'Cmdenv', '-f', str(benchmark.HERE/'omnetpp.ini'), '-c', 'Vii'+profile,
           '-r', '0', '--seed-set='+str(seed), '--result-dir='+str(target), '--sim-time-limit=900s',
           '--*.sensor*.app[0].interval=60s', '--*.sensor*.app[0].offerCount=12']
    (target/'command.json').write_text(json.dumps(cmd, indent=2)+'\n')
    with (target/'run.log').open('w') as stream:
        subprocess.run(cmd, cwd=benchmark.ROOT, stdout=stream, stderr=subprocess.STDOUT, check=True)
    if 'Simulation time limit reached' not in (target/'run.log').read_text():
        raise ValueError(f'{target}: unexpected termination')
    scalars, vectors = list(target.glob('*.sca')), list(target.glob('*.vec'))
    if len(scalars) != 1 or len(vectors) != 1: raise ValueError(f'{target}: missing result files')
    v = benchmark.parse_scalars(scalars[0])
    def get(node, key): return int(v[(node+'.app[0]',key)])
    def total(key): return sum(get(node,key) for node in ('sensorA','sensorB'))
    offered, acknowledged, failed, overflow, queued = (total(k) for k in ('offered','acknowledged','failed','overflow','queued'))
    delivered = get('sink','delivered')
    ack_delays, receipt_delays, joules = benchmark.parse_vectors(vectors[0])
    if offered != 24 or offered != acknowledged+failed+overflow+queued or not acknowledged <= delivered <= offered:
        raise ValueError(f'{target}: accounting mismatch')
    if len(ack_delays) != acknowledged or len(receipt_delays) != delivered:
        raise ValueError(f'{target}: missing delay samples')
    return dict(profile=profile,seed=seed,contact_s=900,offered=offered,delivered=delivered,
                delivered_by_30s=sum(d <= 30 for d in receipt_delays),
                receipt_delay_max_s=max(receipt_delays) if receipt_delays else None,
                acknowledged=acknowledged,attempts=total('attempts'),retries=total('retries'),
                failed=failed,overflow=overflow,queued=queued,duplicates=get('sink','duplicates'),radio_j=joules)


with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
    rows = list(pool.map(run, [(profile,seed) for profile in ('Tone','Tdma') for seed in range(3)]))
with (out/'results.csv').open('w', newline='') as stream:
    writer=csv.DictWriter(stream,fieldnames=rows[0].keys(),lineterminator='\n'); writer.writeheader(); writer.writerows(rows)
print(f'{len(rows)} 900 s contact runs: {out / "results.csv"}')
