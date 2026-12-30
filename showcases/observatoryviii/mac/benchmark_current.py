#!/usr/bin/env python3
"""Run seven packet-level access stacks, retaining failures and complete evidence."""
import argparse, concurrent.futures, csv, hashlib, json, math, os, shlex, shutil, subprocess
from pathlib import Path
import sys
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

APP = ROOT/'src/ardora/applications/observatoryviiimac'
PROFILES = ('Aloha', 'Distance', 'Tone', 'Fama', 'Tdma', 'Rmac', 'Uwan')
HORIZON = 6000
DEADLINE = 300

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def vectors(path, expected_radios):
    ids, samples = {}, {}
    with path.open() as f:
        for line in f:
            if line.startswith('vector '):
                _, num, mod, name, *_ = shlex.split(line)
                if name in ('readingDelay:vector', 'receiptDelay:vector') or (name == 'powerConsumption:vector' and mod.endswith('radio.energyConsumer')):
                    ids[int(num)] = (mod, name); samples[int(num)] = []
            elif line and line[0].isdigit():
                v = line.split(); n = int(v[0])
                if n in ids: samples[n].append((float(v[2]), float(v[3])))
    powers = [(k, v) for k,v in ids.items() if v[1] == 'powerConsumption:vector']
    if len(powers) != expected_radios or len({v[0] for _, v in powers}) != expected_radios:
        raise ValueError(f'expected {expected_radios} distinct radio power vectors, got {len(powers)}')
    joules = 0
    for k, (module, _) in powers:
        data = samples[k]
        if not data or data[0][0] != 0: raise ValueError(f'missing initial power: {module}')
        t, power = data[0]
        for nt, np in data[1:]:
            if nt < t or nt > HORIZON: raise ValueError('invalid power timestamp')
            joules += power * (nt - t); t, power = nt, np
        joules += power * (HORIZON - t)
    receipt_samples = [(t,v) for k, (mod,name) in ids.items() if name == 'receiptDelay:vector' and '.sink.' in mod for t,v in samples[k]]
    for t, delay in receipt_samples:
        if min(abs((t-delay)-4750), abs((t-delay)-4810)) > 2e-6:
            raise ValueError(f'receipt timestamp and delay do not match an offered time: {t}, {delay}')
    receipts = [v for _,v in receipt_samples]
    acks = [v for k, (mod,name) in ids.items() if name == 'readingDelay:vector' and '.sensor[' in mod for _,v in samples[k]]
    return receipts, acks, joules

def prepare_run(argv=None):
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--build', type=Path, default=ROOT); ap.add_argument('--output', type=Path, required=True); ap.add_argument('--mode', choices=('release','debug'), default='release')
    add_jobs(ap)
    ap.add_argument('--seeds', type=int, default=1)
    ap.add_argument('--counts', type=int, nargs='+', default=[8,16,32,64]); ap.add_argument('--profiles', nargs='+', choices=PROFILES, default=PROFILES)
    a = ap.parse_args(argv)
    if a.seeds < 1 or any(n not in (8, 16, 32, 64) for n in a.counts):
        ap.error('invalid seeds or sensor count')
    a.output = a.output.resolve()
    a.output.mkdir(parents=True, exist_ok=True)
    if any(a.output.iterdir()):
        ap.error('output must be empty')
    return a

def main():
    a = prepare_run()
    out = a.output
    build=a.build.resolve(); inet=Path(os.environ['INET_ROOT']); omnet=Path(shutil.which('opp_run')).resolve().parent.parent
    suf='_dbg' if a.mode=='debug' else ''; lib=out/('libObviiiMac'+suf+'.so')
    cmd=['c++','-std=c++17','-fPIC','-shared', '-O0' if suf else '-O2', *([] if suf else ['-DNDEBUG']), '-I'+str(ROOT/'src'), '-I'+str(inet/'src'), '-I'+str(omnet/'include'), *map(str, sorted((HERE/'plugin').glob('*.cc'))), '-o',str(lib), '-L'+str(build/'src'),'-lARDORA'+suf,'-L'+str(inet/'src'),'-lINET'+suf]
    with (out/'build.log').open('w') as f: subprocess.run(cmd,cwd=ROOT,stdout=f,stderr=subprocess.STDOUT,check=True)
    sources=[*sorted((HERE/'plugin').glob('*.cc')),*sorted(APP.glob('*.ned')),HERE/'AccessNetwork.ned',HERE/'current.ini',HERE/'benchmark_current.py']
    binaries=[build/'src'/('libARDORA'+suf+'.so'),inet/'src'/('libINET'+suf+'.so'),omnet/'bin'/('opp_run_'+a.mode),lib]
    (out/'manifest.json').write_text(json.dumps({'mode':a.mode,'horizon_s':HORIZON,'deadline_s':DEADLINE,'compile':cmd,'sources':{str(p.relative_to(ROOT)):digest(p) for p in sources},'binaries':{str(p):digest(p) for p in binaries}},indent=2)+'\n')
    def run(item):
        p,n,seed=item; target=out/f'{p}-{n}-{seed}'; target.mkdir()
        opts=[f'--*.sensors={n}',f'--seed-set={seed}',f'--result-dir={target}']
        for i in range(n):
            angle=2*math.pi*i/n
            opts += [f'--*.sensor[{i}].app[0].nodeId={i+2}', f'--*.sensor[{i}].mobility.initialX={38*math.cos(angle):.9f}m', f'--*.sensor[{i}].mobility.initialY={38*math.sin(angle):.9f}m', f'--*.sensor[{i}].mobility.initialZ=-50m']
        if p=='Tdma':
            opts += [f'--**.wlan[0].mac.slotCount={n+1}','--*.sink.wlan[0].mac.assignedSlot=0']+[f'--*.sensor[{i}].wlan[0].mac.assignedSlot={i+1}' for i in range(n)]
        if p in ('Rmac','Uwan'):
            opts += [f'--**.wlan[0].mac.period={2*(n+1)}s','--*.sink.wlan[0].mac.phase=0s']+[f'--*.sensor[{i}].wlan[0].mac.phase={2*(i+1)}s' for i in range(n)]
            if p=='Rmac': opts += [f'--**.wlan[0].mac.setupSlot={math.ceil(.2+.320000001*(n+1))}s', f'--**.wlan[0].mac.setupSlots={n+1}','--*.sink.wlan[0].mac.setupIndex=0']+[f'--*.sensor[{i}].wlan[0].mac.setupIndex={i+1}' for i in range(n)]
            else: opts += [f'--**.wlan[0].mac.domainSize={n+1}']
        cmd=[str(build/'bin/ardora'),'--'+a.mode,'-l',str(out/'ObviiiMac'),'-u','Cmdenv','-f',str(HERE/'current.ini'),'-c','Viii'+p,'-r','0',*opts]
        (target/'command.json').write_text(json.dumps(cmd,indent=2)+'\n')
        row={'profile':p,'sensors':n,'seed':seed,'status':'failed','error':''}
        try:
            with (target/'run.log').open('w') as f: result=subprocess.run(cmd,cwd=ROOT,stdout=f,stderr=subprocess.STDOUT)
            if result.returncode or 'Simulation time limit reached' not in (target/'run.log').read_text(): raise ValueError(f'simulator exit {result.returncode} or did not reach horizon')
            sca=list(target.glob('*.sca')); vec=list(target.glob('*.vec'))
            if len(sca)!=1 or len(vec)!=1: raise ValueError('missing or ambiguous result files')
            vals={}; params={}
            for line in sca[0].read_text().splitlines():
                if line.startswith('scalar '):
                    _,mod,key,value=shlex.split(line); vals[mod.removeprefix('AccessNetwork.'),key]=float(value)
                elif line.startswith('par '):
                    _,mod,key,value=shlex.split(line); params[mod.removeprefix('AccessNetwork.'),key]=value
            for i in range(n):
                node=f'sensor[{i}].app[0]'
                if params.get((node,'firstOffer')) != '4750s' or params.get((node,'interval')) != '60s' or params.get((node,'offerCount')) != '2':
                    raise ValueError(f'{node}: effective offered timing differs from common workload')
            def v(node,key): return int(vals[node+'.app[0]',key])
            def total(key): return sum(v(f'sensor[{i}]',key) for i in range(n))
            offered,ack,failed,overflow,queued=(total(k) for k in ('offered','acknowledged','failed','overflow','queued'))
            delivered=v('sink','delivered'); counts=[int(vals.get(('sink.app[0]',f'deliveredSource{i+2}'),0)) for i in range(n)]
            if offered != 2*n or offered!=ack+failed+overflow+queued or not ack<=delivered<=offered or sum(counts)!=delivered: raise ValueError('offer, receipt or queue conservation failure')
            receipts,acks,energy=vectors(vec[0],(n+1)*(2 if p=='Tone' else 1))
            if len(receipts)!=delivered or len(acks)!=ack: raise ValueError('delay vector count mismatch')
            schedule_counts = [int(vals[node+'.wlan[0].mac','schedules']) for node in ['sink']+[f'sensor[{i}]' for i in range(n)]] if p in ('Rmac','Uwan') else []
            row.update(status='ok', schedules_at_end=json.dumps(schedule_counts) if schedule_counts else '', offered=offered,delivered=delivered,on_time=sum(d<=DEADLINE for d in receipts),acknowledged=ack,failed=failed,overflow=overflow,queued=queued,retries=total('retries'),duplicates=v('sink','duplicates'),mean_delay_s=sum(receipts)/len(receipts) if receipts else '',max_delay_s=max(receipts) if receipts else '',jain=sum(counts)**2/(n*sum(c*c for c in counts)) if any(counts) else '',radio_j=energy,source_receipts=json.dumps(counts))
        except Exception as e: row['error']=str(e)
        return row
    items=[(p,n,seed) for p in sorted(a.profiles, key=lambda x: (x!='Tone', x)) for n in sorted(a.counts,reverse=True) for seed in range(a.seeds)]
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool: rows=list(pool.map(run,items))
    fields=['profile','sensors','seed','status','error','offered','delivered','on_time','acknowledged','failed','overflow','queued','retries','duplicates','mean_delay_s','max_delay_s','jain','radio_j','source_receipts','schedules_at_end']
    with (out/'results.csv').open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=fields,lineterminator='\n'); w.writeheader();w.writerows(rows)
    print(f'{len(rows)} runs, {sum(r["status"]=="ok" for r in rows)} successful: {out}')
    if any(r['status'] != 'ok' for r in rows): raise SystemExit(1)
if __name__=='__main__': main()
