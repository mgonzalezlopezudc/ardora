#!/usr/bin/env python3
"""Score recorded seasonal flags and isolated shore-rule interventions."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import sys
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'showcases/observatoryvi'))
import rescore

HORIZON = 365 * 72

def write(path, rows):
    with path.open('w', newline='') as f:
        w = csv.DictWriter(f, fieldnames=rows[0].keys(), lineterminator='\n')
        w.writeheader(); w.writerows(rows)

def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()

def match(events, site, sample, end):
    day = sample // 72
    if day not in events: return None
    onset, sector = events[day]
    phase = sample - onset
    y, x = divmod(site % 64, 8)
    if site // 64 == sector and 0 <= phase < 3 and 2 <= y <= 5 and 1 + phase <= x <= 4 + phase and onset < end <= onset + 12:
        return day
    return None

def replay(seed, flags, events, age, cooldown, witnesses):
    latest = [-max(3, age + 1)] * 2048
    last = [-6] * 32
    hits = set(); warnings = []; candidates = {d: 0 for d in events}; suppressed = {d: 0 for d in events}
    for arrival, site, sample in flags:
        if sample < latest[site]: continue
        latest[site] = sample
        end = arrival + 1; sector = site // 64
        if end >= HORIZON or end - sample > age: continue
        peers = [n for n in rescore.NEIGHBORS[site] if end - latest[n] <= age]
        if witnesses == 2 and not peers: continue
        peer = peers[0] if witnesses == 2 else None
        days = {match(events, site, sample, end)}
        if peer is not None: days.add(match(events, peer, latest[peer], end))
        days.discard(None)
        for d in days: candidates[d] += 1
        if end - last[sector] < cooldown:
            for d in days: suppressed[d] += 1
            continue
        last[sector] = end
        hits.update(days)
        warnings.append(dict(seed=seed, warning_id=f'{seed}:{len(warnings)+1}', end=end, sector=sector,
                             sample_id=f'{seed}:{site}:{sample}', peer_sample_id=f'{seed}:{peer}:{latest[peer]}' if peer is not None else '',
                             matched_events=';'.join(f'{seed}:{d}' for d in sorted(days))))
    return hits, warnings, candidates, suppressed

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('raw', type=Path); p.add_argument('output', type=Path)
    a = p.parse_args(); a.output.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((ROOT/'audit/ocean/vi/detection/manifest.json').read_text())
    archived_hashes = json.loads((ROOT/'audit/ocean/vi/hashes.json').read_text())
    expected = {int(r['seed']):r for r in csv.DictReader((ROOT/'audit/ocean/vi/detection/scores.csv').open()) if r['rule']=='seasonal'}
    event_rows=[]; warning_rows=[]; comparisons=[]
    temp = tempfile.TemporaryDirectory()
    scanner = Path(temp.name)/'scan'
    subprocess.run(['c++','-std=c++17','-O3','-Wall','-Wextra','-Werror',str(Path(__file__).with_name('scan.cc')),'-o',str(scanner)],check=True)
    for seed in range(900,908):
        folder=a.raw/str(seed)
        if sha(folder/'events.csv') != archived_hashes[f'{seed}-2']['events.csv'] or sha(folder/'receipts.csv') != manifest['receipts'][str(seed)] or sha(folder/'seasonal/high.csv') != expected[seed]['high_sha256']:
            raise ValueError(f'{seed}: input digest mismatch')
        events = {int(day):(int(onset), int(sector)) for _,day,onset,sector in rescore._integer_rows(folder/'events.csv')}
        if len(events) != 365: raise ValueError('incomplete events')
        flags=list(rescore._receipts(folder/'seasonal/high.csv', HORIZON))
        hit, warnings, candidates, suppressed = replay(seed, flags, events, 2, 6, 2)
        archived=rescore.rescore(folder/'seasonal',365,False)
        if len(hit)!=int(expected[seed]['hits']) or len(warnings)!=int(expected[seed]['alerts']) or archived != {'hits':len(hit),'alerts':len(warnings)}:
            raise ValueError(f'{seed}: scorer mismatch')
        scenarios={'baseline':(hit,warnings), 'no_cooldown':replay(seed,flags,events,2,0,2)[:2], 'age_12':replay(seed,flags,events,12,6,2)[:2], 'one_witness':replay(seed,flags,events,2,6,1)[:2]}
        for scenario,(hits,ws) in scenarios.items():
            comparisons.append(dict(seed=seed,scenario=scenario,hits=len(hits),warnings=len(ws),baseline_misses_recovered=len(hits-hit),baseline_hits_lost=len(hit-hits)))
        warning_rows.extend(warnings)
        # Count patch receipts and flags, irrespective of warning decisions. A late
        # arrival is counted as a receipt but not as a timely flag.
        received={d:0 for d in events}; flagcounts={d:0 for d in events}; timely={d:0 for d in events}
        counts = subprocess.check_output([scanner,folder/'events.csv',folder/'receipts.csv'],text=True).splitlines()
        if len(counts) != 365: raise ValueError('incomplete receipt counts')
        received = dict(enumerate(map(int,counts)))
        for arrival,site,sample in flags:
            d=match(events,site,sample,events[sample//72][0]+1)
            if d is not None:
                flagcounts[d]+=1
                if arrival+1 <= events[d][0]+12 and arrival+1-sample<=2 and arrival+1 < HORIZON: timely[d]+=1
        for d,(onset,sector) in events.items():
            if d in hit: reason='hit'
            elif received[d]==0: reason='no_patch_receipt'
            elif flagcounts[d]==0: reason='no_patch_flag'
            elif timely[d]==0: reason='no_timely_patch_flag'
            elif candidates[d]==0: reason='no_eligible_adjacent_pair'
            elif candidates[d]==suppressed[d]: reason='all_matching_pairs_in_cooldown'
            else: reason='unclassified'
            event_rows.append(dict(event_id=f'{seed}:{d}',seed=seed,day=d,onset=onset,sector=sector,outcome=reason,patch_receipts=received[d],patch_flags=flagcounts[d],timely_patch_flags=timely[d],matching_pair_candidates=candidates[d],suppressed_candidates=suppressed[d]))
        print(seed,len(hit),len(warnings),flush=True)
    if sum(r['outcome']=='hit' for r in event_rows)!=2125 or sum(r['outcome']!='hit' for r in event_rows)!=795 or any(r['outcome']=='unclassified' for r in event_rows): raise ValueError('incomplete outcome classification')
    write(a.output/'events.csv',event_rows);write(a.output/'warnings.csv',warning_rows);write(a.output/'counterfactuals.csv',comparisons)

if __name__=='__main__': main()
