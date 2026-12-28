#!/usr/bin/env python3
"""Exercise packet loss and recovery on the same eight-sensor network."""
import argparse, json, shlex, subprocess
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('--matrix',type=Path,required=True); p.add_argument('--output',type=Path,required=True); a=p.parse_args()
    root=Path(__file__).resolve().parents[3]; out=a.output.resolve(); out.mkdir(parents=True,exist_ok=True)
    if any(out.iterdir()): p.error('output must be empty')
    horizon=json.loads((a.matrix/'manifest.json').read_text())['horizon_s']
    first_offer = 4750 if horizon == 6000 else 550
    summaries=[]
    def run(profile,name,extra,all_sensors=False,active_sources=(0,)):
        target=out/name; target.mkdir()
        original=json.loads((a.matrix/f'{profile}-8-0'/'command.json').read_text())
        cmd=[x for x in original if not x.startswith('--result-dir=')]+[f'--result-dir={target}']+([] if all_sensors else [f'--*.sensor[{i}].app[0].offerCount={int(i in active_sources)}' for i in range(8)])+extra
        (target/'command.json').write_text(json.dumps(cmd,indent=2)+'\n')
        with (target/'run.log').open('w') as f: r=subprocess.run(cmd,cwd=root,stdout=f,stderr=subprocess.STDOUT)
        if r.returncode or 'Simulation time limit reached' not in (target/'run.log').read_text(): raise ValueError(f'{name}: simulation failed')
        sca,=target.glob('*.sca'); vals={}
        for line in sca.read_text().splitlines():
            if line.startswith('scalar '):
                _,mod,key,value=shlex.split(line); vals[mod.removeprefix('AccessNetwork.'),key]=float(value)
        def v(node,key): return int(vals[node+'.app[0]',key])
        return vals,v
    for profile in ('Aloha','Distance','Tone','Fama','Tdma','Uwan'):
        name=profile+'-lost-ack'; vals,v=run(profile,name,['--*.sensor[0].app[0].dropFirstAck=true'])
        ok=(v('sink','delivered')==1 and v('sink','duplicates')>=1 and v('sensor[0]','acknowledged')==1 and v('sensor[0]','retries')>=1 and v('sensor[0]','queued')==0)
        summaries.append(dict(name=name,passed=ok,delivered=v('sink','delivered'),duplicates=v('sink','duplicates'),retries=v('sensor[0]','retries'),acknowledged=v('sensor[0]','acknowledged')))
    vals,v=run('Distance','Distance-lost-cts',['--*.sensor[0].app[0].dropFirstCts=true'])
    summaries.append(dict(name='Distance-lost-cts',passed=v('sink','delivered')==1 and v('sensor[0]','retries')>=1 and v('sensor[0]','acknowledged')==1,delivered=v('sink','delivered'),retries=v('sensor[0]','retries'),acknowledged=v('sensor[0]','acknowledged')))
    vals,v=run('Distance','Distance-warning',[f'--*.sensor[1].app[0].firstOffer={first_offer + 0.8}s','--*.sensor[1].app[0].deferOverheard=false','--**.app[0].maxPropagation=1s','--**.app[0].minHandshake=1.8s'],active_sources=(0,1))
    summaries.append(dict(name='Distance-warning',passed=v('sink','warnings')>=1 and v('sensor[0]','warningsReceived')>=1 and v('sink','delivered')==2,warnings=v('sink','warnings'),warnings_received=v('sensor[0]','warningsReceived'),delivered=v('sink','delivered')))
    vals,v=run('Tone','Tone-contenders',['--**.wlan[0].mac.toneOutcome:vector.vector-recording=true','--**.wlan[0].mac.detectedContenders:vector.vector-recording=true','--**.wlan[0].mac.backoffSlots:vector.vector-recording=true'],all_sensors=True)
    vec,=(out/'Tone-contenders').glob('*.vec'); ids={}; outcomes=[]; backoffs=[]; counts=[]
    with vec.open() as f:
        for line in f:
            if line.startswith('vector '):
                _,number,module,name,*_=shlex.split(line)
                if '.sensor[' in module and name in ('toneOutcome:vector','backoffSlots:vector','detectedContenders:vector'): ids[number]=name
            elif line and line[0].isdigit():
                fields=line.split(); name=ids.get(fields[0])
                if name is None: continue
                value=int(float(fields[3]))
                if name=='toneOutcome:vector': outcomes.append(value)
                elif name=='backoffSlots:vector': backoffs.append(value)
                elif name=='detectedContenders:vector': counts.append(value)
    summaries.append(dict(name='Tone-contenders',passed=bool(outcomes) and 1 in outcomes and bool(backoffs) and all(1<=x<=4 for x in backoffs) and len(counts)==len(outcomes) and all(x==0 for x in counts),outcomes=len(outcomes),busy=outcomes.count(1),backoffs=len(backoffs),binary_count_max=max(counts,default=None)))
    baseline,_=run('Uwan','Uwan-normal-cycle',[])
    vals,v=run('Uwan','Uwan-silent-cycle',['--*.sensor[0].wlan[0].mac.silentCycle=1'])
    missed=int(vals['sink.wlan[0].mac','missed']); normal=int(baseline['sink.wlan[0].mac','missed'])
    summaries.append(dict(name='Uwan-silent-cycle',passed=missed>normal,missed=missed,normal_missed=normal,delivered=v('sink','delivered')))
    (out/'results.json').write_text(json.dumps(summaries,indent=2)+'\n')
    print(json.dumps(summaries,indent=2))
    if not all(s['passed'] for s in summaries): raise SystemExit(1)
if __name__=='__main__': main()
