#!/usr/bin/env python3
"""Replay the eight-sensor R-MAC configuration with longer setup slots."""
import argparse, csv, json, shlex, subprocess
from pathlib import Path

def main():
 p=argparse.ArgumentParser(description=__doc__); p.add_argument('--matrix',type=Path,required=True); p.add_argument('--output',type=Path,required=True); a=p.parse_args()
 out=a.output.resolve(); out.mkdir(parents=True,exist_ok=True)
 if any(out.iterdir()): p.error('output must be empty')
 root=Path(__file__).resolve().parents[3]; original=json.loads((a.matrix/'Rmac-8-0'/'command.json').read_text()); rows=[]
 for name,extra in (('before-offer',['--sim-time-limit=549.999999999s','--cmdenv-express-mode=false','--**.wlan[0].mac.cmdenv-log-level=info']),('full',[])):
  dest=out/name;dest.mkdir()
  cmd=[x for x in original if not x.startswith('--result-dir=')]+[f'--result-dir={dest}','--**.wlan[0].mac.setupSlot=4s',*extra]
  (dest/'command.json').write_text(json.dumps(cmd,indent=2)+'\n')
  with (dest/'run.log').open('w') as f: r=subprocess.run(cmd,cwd=root,stdout=f,stderr=subprocess.STDOUT)
  row={'case':name,'status':'failed','sink_schedules':'','source_min_schedules':'','source_max_schedules':'','delivered':''}
  if r.returncode==0 and 'Simulation time limit reached' in (dest/'run.log').read_text():
   sca,=dest.glob('*.sca'); vals={}
   for line in sca.read_text().splitlines():
    if line.startswith('scalar '):
     _,mod,key,value=shlex.split(line); vals[mod,key]=float(value)
   counts=[int(vals[f'AccessNetwork.{node}.wlan[0].mac','schedules']) for node in ['sink']+[f'sensor[{i}]' for i in range(8)]]
   row.update(status='ok',sink_schedules=counts[0],source_min_schedules=min(counts[1:]),source_max_schedules=max(counts[1:]),delivered=int(vals['AccessNetwork.sink.app[0]','delivered']))
  rows.append(row)
 with (out/'results.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=rows[0],lineterminator='\n');w.writeheader();w.writerows(rows)
 print(json.dumps(rows,indent=2))
 if any(x['status']!='ok' for x in rows): raise SystemExit(1)
if __name__=='__main__': main()
