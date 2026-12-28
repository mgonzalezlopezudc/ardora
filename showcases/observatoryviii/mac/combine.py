#!/usr/bin/env python3
"""Join six matched-profile runs with the separately run corrected R-MAC."""
import argparse, csv, json
from pathlib import Path

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--matrix',type=Path,required=True);p.add_argument('--rmac',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 m=json.loads((a.matrix/'manifest.json').read_text()); r=json.loads((a.rmac/'manifest.json').read_text())
 hashes=set(m['binaries'].values())
 if m['horizon_s']!=6000 or m['deadline_s']!=300 or r['horizon_s']!=6000 or r['deadline_s']!=300 or r['offers_s']!=[4750,4810] or r['library_sha256'] not in hashes or r['plugin_sha256'] not in hashes:
  raise ValueError('horizon, deadline, offers or loaded binary hashes differ')
 with (a.matrix/'results.csv').open() as f: rows=list(csv.DictReader(f)); fields=list(rows[0])
 with (a.rmac/'results.csv').open() as f: other=[x for x in csv.DictReader(f) if x['kind']=='full']
 for x in other:
  row={k:x.get(k,'') for k in fields};row.update(profile='Rmac',seed='0',schedules_at_end='');rows.append(row)
 expected={(p,str(n)) for p in ('Aloha','Distance','Tone','Fama','Tdma','Rmac','Uwan') for n in (8,16,32,64)}
 if len(rows)!=28 or {(x['profile'],x['sensors']) for x in rows}!=expected or any(x['status']!='ok' for x in rows):
  raise ValueError('missing, duplicate or failed matrix arm')
 for row in rows:
  if row['seed']!='0':
   raise ValueError('only seed 0 is matched')
  if row['profile'] not in ('Uwan','Rmac'):
   continue
  n=int(row['sensors'])
  folder=a.rmac/f'full-{n}' if row['profile']=='Rmac' else a.matrix/f'Uwan-{n}-0'
  sca,=folder.glob('*.sca')
  schedules={}
  for line in sca.read_text().splitlines():
   if line.startswith('scalar ') and '.wlan[0].mac schedules ' in line:
    _,node,_,value=line.split()
    if node in schedules:
     raise ValueError(f'{folder}: repeated schedule scalar')
    schedules[node]=int(value)
  nodes=['sink']+[f'sensor[{i}]' for i in range(n)]
  counts=[schedules[f'AccessNetwork.{node}.wlan[0].mac'] for node in nodes]
  if row['profile']=='Uwan' and counts!=json.loads(row['schedules_at_end']):
   raise ValueError(f'{folder}: schedule counts differ')
  row['schedules_at_end']=json.dumps(counts)
 rows.sort(key=lambda x:(x['profile'],int(x['sensors'])))
 with a.output.open('x',newline='') as f:
  w=csv.DictWriter(f,fieldnames=fields,lineterminator='\n');w.writeheader();w.writerows(rows)
 print(f'{len(rows)} matched rows: {a.output}')
if __name__=='__main__':main()
