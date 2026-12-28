#!/usr/bin/env python3
"""Illustrative coupled fleet and link sensitivity, not a native simulator."""
import csv
import hashlib
import json
import math
import sys
from pathlib import Path

HORIZON = 80
TASKS = [(0, 4., 0.), (2, 8., 2.), (4, 6., 5.), (12, 3., 6.), (25, 9., 0.)]

def link(medium, distance, t, bottom=1., ssp=1., opacity=1., alignment=1.):
    """Synthetic margin; positive means delivered. Distance km, time in 20-minute frames."""
    # Straight path from 20 m to 40 m depth, sampled at nine points.
    samples = []
    for i in range(9):
        u = i / 8
        depth = 20 + 20 * u
        seabed = 60 - bottom * 15 * math.sin(math.pi * u)
        speed = 1500 + ssp * 30 * math.sin(2 * math.pi * t / 40) - .08 * depth
        samples.append(dict(fraction=u, depth_m=depth, bottom_m=seabed, speed_m_s=speed))
    depth = samples[-1]['depth_m']
    if medium == 'acoustic':
        clear = all(x['depth_m'] < x['bottom_m'] for x in samples)
        # Trapezoidal integration over equal straight path segments.
        path_m = math.hypot(distance * 1000, 20)
        delay = sum(path_m / 8 * (1/samples[i]['speed_m_s'] + 1/samples[i+1]['speed_m_s']) / 2 for i in range(8))
        speed = path_m / delay
        margin = 15 - 1.8 * distance - .04 * abs(speed - 1500) - bottom * 2 * abs(math.sin(distance / 3))
    elif medium == 'optical':
        margin = 3 - opacity * distance * 4 + 2 * (alignment - 1)
    elif medium == 'magnetic':
        margin = 2 - 3 * math.log10(1 + distance * 10) + 2 * (alignment - 1)
    else:
        raise ValueError(medium)
    result = {'margin': margin, 'delivered': margin >= 0, 'depth_m': depth}
    if medium == 'acoustic':
        result.update(speed_m_s=speed, delay_s=delay, path_clear=clear, samples=samples)
        result['delivered'] = result['delivered'] and clear
    return result

def simulate(config):
    vehicles = [dict(id=i, x=0., y=0., energy=56250., distance=0., propulsion=0., charge=0., state='idle', task=None, target=None, lost=False) for i in range(3)]
    tasks = [dict(id=i, offered=t, x=x, y=y, status='future', owner=None, attempts=0) for i,(t,x,y) in enumerate(TASKS)]
    log=[]; links=[]; visits=0; satellite=0; charge_pool=config.get('charge_pool', 67500.)
    def event(t, kind, **kw): log.append(dict(frame=t, time_min=t*20, kind=kind, **kw))
    def distance(v, x, y): return math.hypot(v['x']-x,v['y']-y)
    for t in range(HORIZON):
        for task in tasks:
            if task['offered']==t: task['status']='pending'; event(t,'offer',task=task['id'])
        if t==14 and config.get('loss',False):
            v=vehicles[1]; v['lost']=True; v['state']='lost'; event(t,'loss',vehicle=v['id'])
            if v['task'] is not None:
                task=tasks[v['task']]; task['status']='pending'; task['owner']=None; event(t,'release',vehicle=v['id'],task=task['id']); v['task']=None
        # A charging visit is a finite shared energy allocation, not an instantaneous reset.
        for v in vehicles:
            if v['lost']: continue
            if v['state']=='charging':
                amount=min(3750., charge_pool, 56250.-v['energy']); v['energy']+=amount; v['charge']+=amount; charge_pool-=amount
                event(t,'charge',vehicle=v['id'],joules=amount)
                if amount < 3750 or v['energy'] >= 56250-1e-9: v['state']='idle'
        if t<55:
            for task in tasks:
                if task['status']!='pending': continue
                candidates=[]
                for v in vehicles:
                    if v['state']!='idle' or v['lost']: continue
                    d=distance(v,task['x'],task['y']); back=math.hypot(task['x'],task['y'])
                    if (d+back+2*config.get('uncertainty',.25))*3000 <= v['energy']:
                        candidates.append((d,v['id']))
                if not candidates: continue
                _,vid=min(candidates); v=vehicles[vid]
                # Assignment must be received over the acoustic control link.
                r=link('acoustic',distance(v,task['x'],task['y']),t,config.get('bottom',1),config.get('ssp',1))
                links.append(dict(frame=t, time_min=t*20, vehicle=vid, task=task['id'], medium='acoustic',**r)); task['attempts']+=1
                if not r['delivered']: continue
                v['state']='task'; v['task']=task['id']; v['target']=(task['x'],task['y']); task['status']='assigned'; task['owner']=vid
                event(t,'assign',vehicle=vid,task=task['id'])
        for v in vehicles:
            if v['lost']: continue
            if t==55 and v['state']=='task':
                task=tasks[v['task']]; task['status']='pending'; task['owner']=None; event(t,'release',vehicle=v['id'],task=task['id']); v['task']=None; v['state']='return'; v['target']=(0.,0.)
            if v['state']=='idle' and (v['energy']<33750 or t>=55) and distance(v,0,0)>1e-9:
                v['state']='return'; v['target']=(0.,0.)
            if v['state'] not in ('task','return'): continue
            tx,ty=v['target']; d=distance(v,tx,ty); step=min(1.,d,v['energy']/3000)
            if d: v['x']+=(tx-v['x'])*step/d; v['y']+=(ty-v['y'])*step/d
            v['distance']+=step; v['propulsion']+=3000*step; v['energy']-=3000*step
            if step+1e-9<d: continue
            if v['state']=='return':
                visits+=1; event(t+1,'service',vehicle=v['id']); v['state']='charging' if t<55 and charge_pool>0 else 'idle'; continue
            task=tasks[v['task']]; task['status']='complete'; event(t+1,'complete',vehicle=v['id'],task=task['id']); v['task']=None; v['state']='idle'
            # Three independent medium controls at each completed task; fallback incurs a tariff.
            for medium in ('acoustic','optical','magnetic'):
                r=link(medium,math.hypot(v['x'],v['y']),t+1,config.get('bottom',1),config.get('ssp',1),config.get('opacity',1),config.get('alignment',1))
                links.append(dict(frame=t+1,time_min=(t+1)*20,vehicle=v['id'],task=task['id'],medium=medium,**r))
            if not links[-3]['delivered']:
                satellite+=1; event(t+1,'satellite',vehicle=v['id'],task=task['id'])
    return dict(config=config, vehicles=vehicles,tasks=tasks,events=log,links=links,service_visits=visits,satellite_messages=satellite,cost=dict(service=visits*25,satellite=satellite*3,total=visits*25+satellite*3), charge_remaining=charge_pool)

CASES = {'normal':{}, 'constrained':{'loss':True,'uncertainty':2.,'charge_pool':7500.,'bottom':2.,'ssp':2.,'opacity':2.,'alignment':.5}, 'loss':{'loss':True}, 'uncertainty':{'uncertainty':2.}, 'environment':{'bottom':2.,'ssp':2.,'opacity':2.,'alignment':.5}, 'charging':{'charge_pool':7500.}}

def docking_link(distance_m, turbidity, alignment):
    return dict(distance_m=distance_m, turbidity=turbidity, alignment=alignment,
                optical_margin=2-turbidity*distance_m+2*(alignment-1),
                magnetic_margin=2-3*math.log10(1+distance_m)+2*(alignment-1))

def main(path):
    out=Path(path); out.mkdir(parents=True,exist_ok=False)
    results={name:simulate(config) for name,config in CASES.items()}
    (out/'results.json').write_text(json.dumps(results,indent=2,sort_keys=True)+'\n')
    docking=[docking_link(d,k,a) for d in (.1,.5,1.,2.) for k in (.2,1.) for a in (1.,.5)]
    (out/'docking.json').write_text(json.dumps(docking,indent=2,sort_keys=True)+'\n')
    source=Path(__file__).read_bytes(); (out/'manifest.json').write_text(json.dumps({'source_sha256':hashlib.sha256(source).hexdigest(),'horizon_frames':HORIZON,'frame_minutes':20,'cases':list(CASES)},indent=2)+'\n')
    with (out/'summary.csv').open('w',newline='') as f:
        w=csv.writer(f,lineterminator='\n'); w.writerow(['case','completed','lost','distance_km','propulsion_j','charged_j','visits','satellite','cost'])
        for name,r in results.items():
            vs=r['vehicles']; w.writerow([name,sum(t['status']=='complete' for t in r['tasks']),sum(v['lost'] for v in vs),round(sum(v['distance'] for v in vs),4),round(sum(v['propulsion'] for v in vs),4),round(sum(v['charge'] for v in vs),4),r['service_visits'],r['satellite_messages'],r['cost']['total']])
if __name__=='__main__': main(sys.argv[1])
