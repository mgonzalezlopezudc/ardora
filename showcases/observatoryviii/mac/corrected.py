#!/usr/bin/env python3
"""Run corrected R-MAC with sized setup slots and a longer shared timeline."""
import argparse, csv, hashlib, json, math, shlex, subprocess
from pathlib import Path
import benchmark

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--matrix',type=Path,required=True); p.add_argument('--build',type=Path,required=True); p.add_argument('--output',type=Path,required=True); a=p.parse_args()
 out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
 if any(out.iterdir()): p.error('output must be empty')
 root=Path(__file__).resolve().parents[3]; runner=a.build.resolve()/'bin/ardora'; lib=a.build.resolve()/'src/libARDORA.so'; plugin=a.matrix.resolve()/'libObviiiMac.so'
 (out/'manifest.json').write_text(json.dumps({'runner':str(runner),'runner_sha256':sha(runner),'library':str(lib),'library_sha256':sha(lib),'plugin':str(plugin),'plugin_sha256':sha(plugin),'script_sha256':sha(Path(__file__)),'horizon_s':6000,'deadline_s':300,'offers_s':[4750,4810]},indent=2)+'\n')
 rows=[]; benchmark.HORIZON=6000
 def run(n,kind):
  dest=out/f'{kind}-{n}';dest.mkdir(); base=json.loads((a.matrix/f'Rmac-{n}-0'/'command.json').read_text())
  slot=math.ceil(.2+.320000001*(n+1))
  cmd=[str(runner),*base[1:]]
  cmd=[x for x in cmd if not x.startswith('--result-dir=')]+[f'--result-dir={dest}',f'--**.wlan[0].mac.setupSlot={2 if kind=="reject" else slot}s','--*.sensor[*].app[0].firstOffer=4750s',f'--sim-time-limit={"4749.999999999s" if kind=="readiness" else "6000s"}']
  (dest/'command.json').write_text(json.dumps(cmd,indent=2)+'\n')
  with (dest/'run.log').open('w') as f: r=subprocess.run(cmd,cwd=root,stdout=f,stderr=subprocess.STDOUT)
  log=(dest/'run.log').read_text(); row={'kind':kind,'sensors':n,'slot_s':2 if kind=='reject' else slot,'status':'failed','error':''}
  if kind=='reject':
   row['status']='ok' if r.returncode!=0 and 'R-MAC setup slots must fit discovery replies and propagation' in log else 'failed'
   if row['status']=='failed': row['error']='missing expected setup capacity rejection'
   return row
  if r.returncode or 'Simulation time limit reached' not in log:
   row['error']=f'simulator exit {r.returncode} or did not reach horizon';return row
  try:
   sca,=dest.glob('*.sca');vals={}
   for line in sca.read_text().splitlines():
    if line.startswith('scalar '):
     _,mod,key,value=shlex.split(line);vals[mod.removeprefix('AccessNetwork.'),key]=float(value)
   counts=[int(vals[node+'.wlan[0].mac','schedules']) for node in ['sink']+[f'sensor[{i}]' for i in range(n)]]
   row.update(sink_schedules=counts[0],source_min_schedules=min(counts[1:]),source_max_schedules=max(counts[1:]))
   def v(node,key): return int(vals[node+'.app[0]',key])
   def total(key):return sum(v(f'sensor[{i}]',key) for i in range(n))
   if kind=='readiness':
    if total('offered')!=0: raise ValueError('offers before readiness snapshot')
    row.update(status='ok',all_know_all=all(x==n for x in counts))
   else:
    offered,ack,failed,overflow,queued=(total(k) for k in ('offered','acknowledged','failed','overflow','queued')); delivered=v('sink','delivered')
    sources=[int(vals.get(('sink.app[0]',f'deliveredSource{i+2}'),0)) for i in range(n)]
    receipts,acks,energy=benchmark.vectors(next(dest.glob('*.vec')),n+1)
    if offered!=n*2 or offered!=ack+failed+overflow+queued or not ack<=delivered<=offered or sum(sources)!=delivered or len(receipts)!=delivered or len(acks)!=ack: raise ValueError('accounting mismatch')
    row.update(status='ok',offered=offered,delivered=delivered,on_time=sum(d<=300 for d in receipts),acknowledged=ack,failed=failed,overflow=overflow,queued=queued,retries=total('retries'),duplicates=v('sink','duplicates'),mean_delay_s=sum(receipts)/len(receipts) if receipts else '',max_delay_s=max(receipts) if receipts else '',jain=sum(sources)**2/(n*sum(x*x for x in sources)) if any(sources) else '',radio_j=energy,source_receipts=json.dumps(sources))
  except Exception as e:row['error']=str(e)
  return row
 for n in (64,32,16,8):
  rows.append(run(n,'readiness'));rows.append(run(n,'full'))
 rows.append(run(8,'reject'))
 fields=['kind','sensors','slot_s','status','error','sink_schedules','source_min_schedules','source_max_schedules','all_know_all','offered','delivered','on_time','acknowledged','failed','overflow','queued','retries','duplicates','mean_delay_s','max_delay_s','jain','radio_j','source_receipts']
 with (out/'results.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=fields,lineterminator='\n');w.writeheader();w.writerows(rows)
 print(f'{len(rows)} corrected checks; {sum(x["status"]=="ok" for x in rows)} passed')
 if any(x['status']!='ok' for x in rows):raise SystemExit(1)
if __name__=='__main__':main()
