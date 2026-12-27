#!/usr/bin/env python3
"""Join sparse truth-patch lifecycle traces to the shore outcome table."""
import argparse
import collections
import csv
import gzip
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('lifecycle',type=Path);p.add_argument('shore',type=Path);p.add_argument('output',type=Path)
    a=p.parse_args()
    events={r['event_id']:r for r in csv.DictReader((a.shore/'events.csv').open())}
    counters={e:collections.Counter() for e in events}; samples={}; terminals=collections.Counter()
    for seed in range(900,908):
        with gzip.open(a.lifecycle/f'{seed}.csv.gz','rt',newline='') as f:
            for row in csv.DictReader(f):
                e=row['event_id']; kind=row['kind']; c=counters[e]; c[kind]+=1
                if kind not in ('decision','sample') and samples.get(row['sample_id']) != e:
                    raise ValueError(f"unlinked {kind}: {row['sample_id']}")
                if kind=='decision':
                    tick=int(row['tick']); site=int(row['site']); period=int(row['period'])
                    if row['failed']=='1': c['failed_decisions']+=1
                    if row['running']=='0' or row['can_sample']=='0': c['energy_blocked_decisions']+=1
                    if period and (site+tick)%period==0: c['scheduled_decisions']+=1
                    if row['queued']=='1': c['queued_decisions']+=1
                    scheduled=bool(period and (site+tick)%period==0)
                    healthy=row['failed']=='0'; empty=row['queued']=='0'; energy=row['can_sample']=='1'
                    if not scheduled and period and healthy and empty and energy: c['remove_schedule_block']+=1
                    if scheduled and not healthy and empty and energy: c['remove_fault_block']+=1
                    if scheduled and healthy and not empty and energy: c['remove_queue_block']+=1
                    if scheduled and healthy and empty and not energy: c['remove_sample_energy_block']+=1
                elif kind=='pending':
                    if row['failed']=='1': c['failed_pending']+=1
                    if row['can_transmit']=='0': c['energy_blocked_pending']+=1
                elif kind=='sample':
                    key=row['sample_id']
                    if key in samples: raise ValueError(f'duplicate sample {key}')
                    samples[key]=e
                elif kind in ('local_expiry','expiry','delivery','capacity_drop','stale_offer'):
                    if row['sample_id'] not in samples: raise ValueError('terminal event without sample')
                    terminals[row['sample_id']]+=1
                    if kind=='delivery':
                        delay=int(row['tick'])-int(row['sample_id'].rsplit(':',1)[1])
                        c['delivery_delay_slots']+=delay
                        c['max_delivery_delay_slots']=max(c['max_delivery_delay_slots'],delay)
                        if delay>1: c['too_old_on_delivery']+=1
                elif kind=='transmit':
                    if row['medium']=='0': c['no_acoustic_credit_attempts']+=1
                    if row['success']=='0': c['failed_transmissions']+=1
                    c['radio_energy_j']+=float(row['energy_j'])
    if any(terminals[k]!=1 for k in samples): raise ValueError('tracked samples lack a unique terminal outcome')
    rows=[]
    for e,r in events.items():
        c=counters[e]
        if c['decision']!=48: raise ValueError(f'{e}: expected 48 patch opportunities')
        if c['delivery']!=int(r['patch_receipts']): raise ValueError(f'{e}: delivery and receipt mismatch')
        rows.append(dict(**r, samples=c['sample'], packet_attempts=c['transmit'], failed_packet_attempts=c['failed_transmissions'], no_acoustic_credit_attempts=c['no_acoustic_credit_attempts'], fault_blocked_pending=c['failed_pending'], transmit_energy_blocked_pending=c['energy_blocked_pending'], packet_energy_j=f"{c['radio_energy_j']:.9f}", submitted_bundles=c['submit'], delivered_bundles=c['delivery'], delivery_delay_slots=c['delivery_delay_slots'], max_delivery_delay_slots=c['max_delivery_delay_slots'], too_old_on_delivery=c['too_old_on_delivery'], local_expiries=c['local_expiry'], bundle_expiries=c['expiry'], bundle_drops=c['capacity_drop']+c['stale_offer'], scheduled_opportunities=c['scheduled_decisions'], sensor_fault_opportunities=c['failed_decisions'], energy_blocked_opportunities=c['energy_blocked_decisions'], queued_opportunities=c['queued_decisions'], remove_schedule_block=c['remove_schedule_block'], remove_fault_block=c['remove_fault_block'], remove_queue_block=c['remove_queue_block'], remove_sample_energy_block=c['remove_sample_energy_block']))
    a.output.parent.mkdir(parents=True,exist_ok=True)
    with a.output.open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n');w.writeheader();w.writerows(rows)
    print(len(rows),'events,',len(samples),'tracked samples, all terminal and delivery counts reconciled')

if __name__=='__main__':main()
