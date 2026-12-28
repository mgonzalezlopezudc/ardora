#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the matched AIS experiments and export their observed shore tracks."""
import argparse
import bisect
import csv
import json
import math
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SCALE = 111195.079734  # metres per degree, display projection at the equator


def waypoints(name):
    with (HERE / name).open(newline='') as f:
        return [(float(r['time']), float(r['latitude']), float(r['longitude'])) for r in csv.DictReader(f)]


def true_position(points, t):
    # GnssTrackMobility follows great-circle arcs between timed waypoints.
    i = max(0, min(len(points) - 2, bisect.bisect_right([p[0] for p in points], t) - 1))
    a, b = points[i:i + 2]
    f = max(0, min(1, (t - a[0]) / (b[0] - a[0])))
    def vector(p):
        lat, lon = map(math.radians, p[1:])
        return math.cos(lat) * math.cos(lon), math.cos(lat) * math.sin(lon), math.sin(lat)
    u, v = vector(a), vector(b)
    angle = math.acos(max(-1, min(1, sum(x*y for x, y in zip(u, v)))))
    if angle < 1e-12:
        w = u
    else:
        w = [(math.sin((1-f)*angle)*x + math.sin(f*angle)*y)/math.sin(angle) for x, y in zip(u, v)]
    return [math.degrees(math.atan2(w[1], w[0]))*SCALE,
            math.degrees(math.atan2(w[2], math.hypot(w[0], w[1])))*SCALE]


def rounded(p):
    return [round(x, 2) for x in p]


def run(config, directory, tracks):
    cmd = ['ardora', '--release', '-u', 'Cmdenv', '-c', config, '-r', '0', '--result-dir=' + str(directory)]
    proc = subprocess.run(cmd, cwd=HERE, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if proc.returncode or 'Simulation time limit reached' not in proc.stdout:
        raise RuntimeError(f'{config} failed or did not reach time limit:\n{proc.stdout}')
    rows = list(csv.reader((directory / (config + '-0.csv')).open(newline='')))
    if rows[0][0:2] != ['RUN', '1'] or rows[-1] != ['COMPLETE', '300000000000000']:
        raise ValueError(f'{config}: incomplete or unexpected observation')
    tick = 10 ** int(rows[0][3])
    stations = {int(r[1]): r[2].rsplit('.', 1)[-1] for r in rows if r[0] == 'STATION'}
    source_ids = [next(k for k, v in stations.items() if v == f'ship[{i}]') for i in range(2)]
    shore_id = next(k for k, v in stations.items() if v == 'shore')
    ticks_per_second = 10 ** -int(rows[0][3])
    seen = set()
    samples = [{ 't': t, 'ships': [None, None] } for t in range(300)]
    for r in rows:
        if r[0] != 'TRACK' or int(r[2]) not in source_ids:
            continue
        if int(r[1]) != shore_id:
            raise ValueError(f'{config}: unexpected tracker receiver')
        i = source_ids.index(int(r[2]))
        t, remainder = divmod(int(r[3]), ticks_per_second)
        if remainder or not 0 <= t <= 300 or (i, t) in seen:
            raise ValueError(f'{config}: invalid or duplicate tracker sample {r}')
        seen.add((i, t))
        if t == 300:
            continue
        prediction = rounded([float(r[9])*SCALE, float(r[8])*SCALE]) if r[8] and r[9] else None
        p = true_position(tracks[i], t)
        samples[t]['ships'][i] = {'true': rounded(p), 'predicted': prediction,
                                  'status': ['unavailable', 'fresh', 'stale', 'expired'][int(r[4])],
                                  'age': round(int(r[5])*tick, 3) if r[5] else None}
    if any(any(s is None for s in row['ships']) for row in samples):
        raise ValueError(f'{config}: missing tracker samples')
    reports = [[], []]
    for r in rows:
        if r[0] != 'DELIVERY' or int(r[1]) != shore_id or int(r[2]) not in (244001001, 244001002):
            continue
        i = int(r[2])-244001001
        t = int(r[7])*tick
        observed = [int(r[9])/600000*SCALE, int(r[8])/600000*SCALE]
        if math.dist(observed, true_position(tracks[i], t)) > 5:
            raise ValueError(f'{config}: report disagrees with prescribed motion at {t}')
        reports[i].append(round(t, 6))
    if not all(reports):
        raise ValueError(f'{config}: missing shore deliveries')
    errors = [(s['t'], math.dist(s['ships'][0]['true'], s['ships'][0]['predicted']))
              for s in samples if s['ships'][0]['predicted'] is not None]
    tmax, maximum = max(errors, key=lambda x:x[1])
    return {'samples': samples, 'reports': reports,
            'metrics': {'maximum_error_m': round(maximum, 2), 'maximum_error_time_s': tmax,
                        'error_at_180_s_m': round(math.dist(samples[180]['ships'][0]['true'], samples[180]['ships'][0]['predicted']), 2)}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='compare fresh runs to saved trace.json')
    args = parser.parse_args()
    tracks = [waypoints('turn.csv'), waypoints('crossing.csv')]
    with tempfile.TemporaryDirectory(prefix='ardora-blind-turn-') as tmp:
        runs = {}
        for c in ('Clear', 'Blind'):
            directory = Path(tmp) / c
            directory.mkdir()
            runs[c] = run(c, directory, tracks)
    clear, blind = runs['Clear'], runs['Blind']
    if any(100 <= t < 210 for t in blind['reports'][0]) or not any(100 <= t < 210 for t in clear['reports'][0]):
        raise ValueError('outage/control delivery contrast missing')
    if not any(t > 210 for t in blind['reports'][0]) or blind['metrics']['error_at_180_s_m'] < 500:
        raise ValueError('missing recovery or insufficient prediction divergence')
    if clear['metrics']['error_at_180_s_m'] >= 1:
        raise ValueError('control error at 180 s is too large')
    recovery = next(t for t in blind['reports'][0] if t > 210)
    recovered = blind['samples'][math.ceil(recovery)]['ships'][0]
    if recovered['status'] != 'fresh' or recovered['predicted'] is None or math.dist(recovered['true'], recovered['predicted']) >= 5:
        raise ValueError('first post-recovery sample is not a fresh accurate prediction')
    pair = blind['samples'][183]['ships']
    control = clear['samples'][183]['ships'][0]
    if (pair[0]['status'] != 'stale' or pair[0]['predicted'] is None
            or math.dist(pair[0]['predicted'], pair[1]['true']) > 2
            or math.dist(pair[0]['true'], pair[1]['true']) < 780
            or control['status'] != 'fresh' or control['predicted'] is None
            or math.dist(control['true'], control['predicted']) >= 1):
        raise ValueError('crossing demonstration or control is inconsistent')
    result = {'schema': 1, 'units': {'time': 's', 'position': 'local east,north metres'},
              'duration_s': 300, 'outage_s': [100, 210], 'turn_s': 100,
              'ships': ['turning vessel', 'crossing vessel'], 'runs': runs}
    content = json.dumps(result, separators=(',', ':'), ensure_ascii=False) + '\n'
    target = HERE / 'trace.json'
    if args.check:
        if target.read_text() != content:
            raise SystemExit('trace.json differs from fresh simulation runs')
        print('trace.json matches fresh Clear and Blind runs')
    else:
        target.write_text(content)
        print('Wrote', target)
    for name, run_data in runs.items():
        print(name, run_data['metrics'], 'ship 0 deliveries:', run_data['reports'][0])


if __name__ == '__main__':
    main()
