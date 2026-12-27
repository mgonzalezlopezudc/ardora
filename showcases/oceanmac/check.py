#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise the experimental UWAN peer and timing primitives."""
import argparse
import json
import math
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--mode', choices=('release', 'debug'), required=True)
p.add_argument('--output', type=Path, required=True)
args = p.parse_args()
out = args.output.resolve()
out.mkdir(parents=True, exist_ok=False)
flags = ['-O2', '-DNDEBUG'] if args.mode == 'release' else ['-O0', '-g']
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'timing-test'
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', *flags,
                    '-I', str(root / 'src'), str(root / 'showcases/oceanmac/timing_test.cc'), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
cases = {}
for case in ('ScheduleLearning', 'MissingSync', 'LostCycle', 'LostNeighbor', 'Join', 'Guard', 'Battery', 'AlwaysOn'):
    folder = out / case
    run = subprocess.run(['ardora', '--' + args.mode, '-u', 'Cmdenv', '-f', 'omnetpp.ini', '-c', case,
                          '-r', '0', '--result-dir=' + str(folder)], cwd=root / 'showcases/oceanmac',
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    (out / (case + '.log')).write_text(run.stdout)
    if run.returncode or 'Simulation time limit reached' not in run.stdout or 'Calling finish()' not in run.stdout:
        raise RuntimeError(case + ' did not complete')
    sca, = folder.glob('*.sca')
    cases[case] = {node + '.' + name: float(value) for node, name, value in re.findall(
        r'^scalar OceanAccess\.peer\[(\d+)\]\.app\[0\] (rescheduled|sent|dataSent|dataReceived|learned|wakeCount|queued|missed|forgotten|hellosSent|hellosReceived) (\S+)', sca.read_text(), re.M)}
a, b = cases['ScheduleLearning'], cases['MissingSync']
if not (a['0.dataSent'] == 2 and a['1.dataReceived'] == 2 and a['1.learned'] == 1 and a['1.wakeCount'] > 0):
    raise RuntimeError('schedule learning failed')
if not (b['0.dataSent'] == 2 and b['1.dataReceived'] == 0 and b['1.learned'] == 0):
    raise RuntimeError('missing setup synchronization did not prevent reception')
c, d = cases['LostCycle'], cases['LostNeighbor']
if not (c['0.missed'] == 1 and c['0.hellosReceived'] == 1 and c['1.hellosSent'] == 1 and c['0.forgotten'] == 0):
    raise RuntimeError('missing neighbor HELLO recovery failed')
if not (d['0.missed'] == 2 and d['0.forgotten'] == 1 and d['0.hellosReceived'] == 0):
    raise RuntimeError('failed neighbor was not forgotten after two missed cycles')
join, guard = cases['Join'], cases['Guard']
if join['0.hellosSent'] != 1 or join['1.hellosReceived'] != 1 or join['1.dataReceived'] != 2:
    raise RuntimeError('newcomer failed to announce its schedule')
if guard['0.rescheduled'] != 1 or guard['1.dataReceived'] != 2 or guard['0.missed']:
    raise RuntimeError('guard failed to move traffic around reception windows')


def radio_energy(case):
    vec, = (out / case).glob('*.vec')
    state = {}
    for line in vec.read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == 'vector' and fields[2].endswith('.radio.energyConsumer') and fields[3] == 'powerConsumption:vector':
            state[fields[1]] = None
        elif fields[0] in state:
            t, power = map(float, fields[2:])
            start, watts, joules = state[fields[0]] or (0, 0, 0)
            if not (start <= t <= 17 and math.isfinite(power) and power >= 0) or (state[fields[0]] is None and t):
                raise ValueError(line)
            state[fields[0]] = t, power, joules + (t - start) * watts
    if len(state) != 2 or cases[case]['1.dataReceived'] != 2:
        raise ValueError(case)
    return sum(total + (17 - t) * watts for t, watts, total in state.values())


for case in ('Battery', 'AlwaysOn'):
    cases[case]['radioJ'] = radio_energy(case)
if not 0 < cases['Battery']['radioJ'] < cases['AlwaysOn']['radioJ']:
    raise ValueError('duty cycling did not save radio energy')
result = {'mode': args.mode, 'timing_test': 'passed', 'simulations_run': len(cases), 'cases': cases}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n')
print('Ocean MAC checks passed:', out)
