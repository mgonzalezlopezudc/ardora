#!/usr/bin/env python3
"""Check receipt timestamps against effective source offer parameters."""
import argparse, re, shlex
from pathlib import Path

def verify(folder):
 sca,=folder.glob('*.sca'); vec,=folder.glob('*.vec'); params={}; delivered=None
 for line in sca.read_text().splitlines():
  if line.startswith('par '):
   _,module,key,value=shlex.split(line)
   match=re.fullmatch(r'AccessNetwork\.sensor\[(\d+)\]\.app\[0\]',module)
   if match and key in ('firstOffer','interval','offerCount'): params[int(match[1]),key]=value
  elif line.startswith('scalar AccessNetwork.sink.app[0] delivered '): delivered=int(float(shlex.split(line)[-1]))
 sources={i for i,k in params}; n=len(sources)
 if not n or sources != set(range(n)) or delivered is None: raise ValueError(f'{folder}: missing source identities or sink count')
 for i in range(n):
  if [params.get((i,k)) for k in ('firstOffer','interval','offerCount')] != ['4750s','60s','2']:
   raise ValueError(f'{folder}: unexpected effective offered timing for sensor {i}')
 ids=set(); samples=[]
 with vec.open() as f:
  for line in f:
   if line.startswith('vector '):
    _,num,mod,name,*_=shlex.split(line)
    if mod=='AccessNetwork.sink.app[0]' and name=='receiptDelay:vector': ids.add(num)
   elif line and line[0].isdigit():
    fields=line.split()
    if fields[0] in ids: samples.append((float(fields[2]),float(fields[3])))
 if len(ids)!=1 or len(samples)!=delivered: raise ValueError(f'{folder}: receipt vector/count mismatch')
 for t,delay in samples:
  if min(abs(t-delay-4750),abs(t-delay-4810))>2e-6:
   raise ValueError(f'{folder}: receipt {t}, delay {delay} does not match an offer')
 return n,len(samples)

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('folders',type=Path,nargs='+');a=p.parse_args()
 for folder in a.folders:
  n,count=verify(folder);print(f'{folder}: {n} sources, {count} matched receipts')
if __name__=='__main__':main()
