#!/usr/bin/env python3
"""Regenerate VI P2 with trace-only instrumentation and validate the run."""
import argparse
import concurrent.futures
import csv
import gzip
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

sys.path.insert(0,str(ROOT/'showcases/observatoryvi'))
from check import parse

def sha(path):
    with path.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    add_jobs(p)
    args=p.parse_args(); out=args.output.resolve(); out.mkdir(parents=True,exist_ok=False)
    build=out/'build'
    subprocess.run([sys.executable,HERE/'instrument.py',build],check=True)
    subprocess.run(['c++','-std=c++17','-O3','-Wall','-Wextra','-Werror','-I',build,'-I',ROOT/'src',build/'study.cc','-o',build/'study'],check=True)
    baseline={int(r['seed']):r for r in csv.DictReader((ROOT/'audit/ocean/vi/runs.csv').open()) if r['policy']=='2'}
    hashes=json.loads((ROOT/'audit/ocean/vi/hashes.json').read_text())
    def run(seed):
        folder=out/str(seed); folder.mkdir()
        result=subprocess.check_output([build/'study',str(seed),'2','365','24','0',folder],text=True)
        row,=csv.DictReader(result.splitlines())
        if parse(row)!=parse(baseline[seed]): raise ValueError(f'{seed}: summary differs')
        for name in ('events.csv','high.csv','daily.csv'):
            if sha(folder/name)!=hashes[f'{seed}-2'][name]: raise ValueError(f'{seed}: {name} differs')
        trace=folder/'lifecycle.csv'
        with trace.open(newline='') as f:
            for i,r in enumerate(csv.reader(f),1):
                if len(r)!=17: raise ValueError(f'{seed}: malformed trace row {i}: {r}')
        digest=sha(trace)
        with trace.open('rb') as src, (out/f'{seed}.csv.gz').open('wb') as dest:
            with gzip.GzipFile(filename='',mode='wb',fileobj=dest,mtime=0) as zipped: shutil.copyfileobj(src,zipped)
        shutil.rmtree(folder)
        print(seed,digest,flush=True)
        return seed,digest
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        identities=dict(pool.map(run,range(900,908)))
    sources = [HERE/'instrument.py', HERE/'run_lifecycle.py', ROOT/'showcases/observatoryvi/study.cc', ROOT/'showcases/observatoryvi/check.py', ROOT/'audit/ocean/vi/runs.csv', ROOT/'audit/ocean/vi/hashes.json', ROOT/'src/ardora/applications/observatoryfleet/FleetEnvironment.h'] + sorted((ROOT/'src/ardora/applications/observatoryvi').glob('*.h'))
    (out/'manifest.json').write_text(json.dumps({'uncompressed_trace_sha256':identities,'compiler':subprocess.check_output(['c++','--version'],text=True).splitlines()[0], 'sources': {str(p.relative_to(ROOT)): sha(p) for p in sources}},indent=2,sort_keys=True)+'\n')
    shutil.rmtree(build)

if __name__=='__main__': main()
