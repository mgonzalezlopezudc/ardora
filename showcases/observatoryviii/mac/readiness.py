#!/usr/bin/env python3
"""Stop identical setup-only runs one nanosecond before the first offer."""
import argparse, csv, json, shlex, subprocess
from pathlib import Path

def main():
 p=argparse.ArgumentParser(description=__doc__); p.add_argument('--matrix',type=Path,required=True); p.add_argument('--output',type=Path,required=True); p.add_argument('--profiles',nargs='+',choices=('Rmac','Uwan'),default=('Rmac','Uwan')); p.add_argument('--counts',nargs='+',type=int,choices=(8,16,32,64),default=(8,16,32,64)); a=p.parse_args()
 out=a.output.resolve(); out.mkdir(parents=True,exist_ok=True)
 if any(out.iterdir()): p.error('output must be empty')
 root=Path(__file__).resolve().parents[3]; rows=[]
 horizon=json.loads((a.matrix/'manifest.json').read_text())['horizon_s']
 before='4749.999999999s' if horizon==6000 else '549.999999999s'
 for profile in a.profiles:
  for n in a.counts:
   dest=out/f'{profile}-{n}'; dest.mkdir()
   base=json.loads((a.matrix/f'{profile}-{n}-0'/'command.json').read_text())
   cmd=[x for x in base if not x.startswith('--result-dir=')]+[f'--result-dir={dest}',f'--sim-time-limit={before}']
   (dest/'command.json').write_text(json.dumps(cmd,indent=2)+'\n')
   with (dest/'run.log').open('w') as f: r=subprocess.run(cmd,cwd=root,stdout=f,stderr=subprocess.STDOUT)
   row={'profile':profile,'sensors':n,'status':'failed','sink_schedules':'','source_min_schedules':'','source_max_schedules':'','all_know_all':''}
   if r.returncode==0 and 'Simulation time limit reached' in (dest/'run.log').read_text():
    sca,=dest.glob('*.sca'); vals={}
    for line in sca.read_text().splitlines():
     if line.startswith('scalar '):
      _,mod,key,value=shlex.split(line)
      if key in ('schedules','offered'): vals[mod,key]=int(float(value))
    nodes=['sink']+[f'sensor[{i}]' for i in range(n)]
    keys=[f'AccessNetwork.{x}.wlan[0].mac' for x in nodes]
    if all((k,'schedules') in vals for k in keys) and all(vals.get((f'AccessNetwork.sensor[{i}].app[0]','offered')) == 0 for i in range(n)):
     values=[vals[k,'schedules'] for k in keys]; row.update(status='ok',sink_schedules=values[0],source_min_schedules=min(values[1:]),source_max_schedules=max(values[1:]),all_know_all=all(v==n for v in values))
   rows.append(row)
 with (out/'results.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=rows[0],lineterminator='\n'); w.writeheader();w.writerows(rows)
 print(json.dumps(rows,indent=2))
 if any(r['status']!='ok' for r in rows): raise SystemExit(1)
if __name__=='__main__': main()
