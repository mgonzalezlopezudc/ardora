# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare simulator PER interpolation and power-state integral with observations."""
import argparse
import bisect
import csv
import math
from pathlib import Path
import shlex


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(sca, vec, table):
    scalars, statistics = {}, {}
    current = None
    for line in sca.read_text().splitlines():
        part = shlex.split(line)
        if not part: continue
        if part[0] == 'scalar' and len(part) == 4:
            scalars[(part[1], part[2])] = float(part[3])
        elif part[0] == 'statistic' and len(part) == 3:
            current = (part[1], part[2])
        elif part[0] == 'field' and current is not None and len(part) == 3:
            statistics[current+(part[1],)] = float(part[2])
        elif part[0] not in ('field', 'attr', 'bin'):
            current = None
    receiver = 'WaveformPerEnergy.receiver.receiver'
    attempts = scalars[(receiver, 'PER attempts')]
    failures = scalars[(receiver, 'PER failures')]
    outside = scalars[(receiver, 'PER outside table range')]
    require(attempts == 999 and outside == 0, 'unexpected attempts or out-of-range lookup')
    radio = 'WaveformPerEnergy.receiver'
    snir = statistics[(radio, 'minSnir:histogram', 'mean')]
    require(statistics[(radio, 'minSnir:histogram', 'count')] == attempts and
            statistics[(radio, 'packetErrorRate:histogram', 'count')] == attempts and
            statistics[(radio, 'minSnir:histogram', 'min')] == statistics[(radio, 'minSnir:histogram', 'max')],
            'expected a constant isolated link and one sample per attempt')
    prediction = statistics[(radio, 'packetErrorRate:histogram', 'mean')]
    with table.open() as f:
        rows = [(float(r['snir_db']), float(r['per'])) for r in csv.DictReader(f)]
    db = 10*math.log10(snir)
    i = bisect.bisect_right([r[0] for r in rows], db)-1
    require(0 <= i < len(rows)-1, 'SNIR outside calibrated knots')
    x, p = rows[i]; x2, p2 = rows[i+1]
    expected = p+(p2-p)*(db-x)/(x2-x)
    require(abs(expected-prediction) < 1e-10, 'table interpolation mismatch')
    tolerance = 6*math.sqrt(expected*(1-expected)/attempts)+1/attempts
    require(abs(failures/attempts-expected) < tolerance, 'runtime failures diverge from fitted PER')
    ids, values = {}, {}
    for line in vec.read_text().splitlines():
        p = line.split()
        if len(p) >= 5 and p[0] == 'vector':
            ids[p[1]] = (p[2], p[3])
        elif len(p) == 4 and p[0] in ids:
            values.setdefault(ids[p[0]], []).append((float(p[2]),float(p[3])))
    state = values[(radio, 'receptionState:vector')]
    power = values[(radio+'.energyConsumer', 'powerConsumption:vector')]
    storage = values[('WaveformPerEnergy.energyStorage', 'residualEnergyCapacity:vector')]
    for trace in (state, power, storage):
        require(all(math.isfinite(t) and t >= 0 and math.isfinite(y) for t, y in trace) and
                all(x[0] <= y[0] for x, y in zip(trace, trace[1:])), 'invalid observation or timestamp')
    # Collapse simultaneous changes, retaining the final state at each time.
    states = dict(state); powers = dict(power)
    require(set(states) == set(powers), 'state and power changes differ')
    for t, value in states.items():
        require(value in (1, 3) and math.isclose(powers[t], {1:.1, 3:.5}[value], abs_tol=1e-12), 'power disagrees with observed radio state')
    times = sorted(states)
    require(times[0] == 0 and len(times) > 1000, 'missing state intervals')
    durations = {1:0., 3:0.}
    for a,b in zip(times,times[1:]): durations[int(states[a])] += b-a
    # Compare every recorded capacity against independent state integration.
    j, consumed, last, worst = 0, 0., 0., 0.
    for t, observed in storage:
        while j+1 < len(times) and times[j+1] <= t:
            next_t = times[j+1]
            consumed += (next_t-last)*powers[times[j]]
            last = next_t; j += 1
        predicted = 1000-consumed-(t-last)*powers[times[j]]
        worst = max(worst, abs(predicted-observed))
    require(len(storage)>1000 and worst < 1e-8, 'energy integral differs from storage observations')
    print(f'SNIR={db:.6f} dB, fitted PER={expected:.8f}, failures={int(failures)}/{int(attempts)}, tolerance={tolerance:.6f}')
    print(f'Observed intervals through {times[-1]:.3f} s: idle={durations[1]:.6f} s, receiving={durations[3]:.6f} s; {len(storage)} storage samples, max integral error={worst:.3g} J')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('sca',type=Path); p.add_argument('vec',type=Path); p.add_argument('table',type=Path)
    a=p.parse_args(); check(a.sca,a.vec,a.table)

if __name__ == '__main__': main()
