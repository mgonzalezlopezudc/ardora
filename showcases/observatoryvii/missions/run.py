#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Write reproducible decision traces and summaries for four fixed controls."""
from dataclasses import asdict
import hashlib
import json
from pathlib import Path
import sys
from fleet import run
from coordination import localization, rendezvous

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=False)
cases = {'loss': {}, 'no-loss': {'loss': False}, 'delayed': {'delayed': True}, 'uncertain': {'error': 20}}
summary = {}
for name, options in cases.items():
    vehicles, tasks, trace = run(**options)
    (out / f'{name}.json').write_text(json.dumps({'options': options, 'vehicles': [asdict(v) for v in vehicles], 'tasks': [asdict(t) for t in tasks], 'trace': trace}, indent=2) + '\n')
    summary[name] = {'completed': sum(t.status == 'completed' for t in tasks),
                     'pending': sum(t.status == 'pending' for t in tasks),
                     'task_arrivals': {t.name: t.arrived for t in tasks},
                     'owners': {t.name: t.owner for t in tasks},
                     'vehicles': {v.name: {'energy_j': v.energy, 'propulsion_j': v.propulsion, 'maneuver_j': v.maneuver, 'returned': v.returned, 'lost': v.lost} for v in vehicles}}
(out / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
(out / 'coordination.json').write_text(json.dumps({
    'fix': localization(), 'delayed-fix': localization(delay=3),
    'meeting': rendezvous(), 'missed-meeting': rendezvous(late=True),
    'energy-refusal': rendezvous(collector_energy=55)}, indent=2) + '\n')
files = [Path(__file__), *(Path(__file__).with_name(x) for x in ('fleet.py', 'coordination.py', 'test_fleet.py', 'test_coordination.py', 'check_native.py'))]
(out / 'sources.json').write_text(json.dumps({f.name: hashlib.sha256(f.read_bytes()).hexdigest() for f in files}, indent=2) + '\n')
