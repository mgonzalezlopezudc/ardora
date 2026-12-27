#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Validate the spatial channel, propagation, gauge replay and synthetic receiver."""
import argparse
import cmath
import csv
import json
import math
from pathlib import Path
import subprocess
import sys

import numpy as np

import prepare
import motion

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CHANNEL = HERE / 'channel-v3.txt'


def require(valid, reason):
    if not valid:
        raise ValueError(reason)


def run(command, log, *, cwd=ROOT, failure=None, **options):
    with log.open('w') as stream:
        result = subprocess.run(command, cwd=cwd, text=True, stdout=stream, stderr=subprocess.STDOUT, **options)
    if failure:
        require(result.returncode and failure in log.read_text(), f'Expected {failure}, see {log}')
    else:
        require(not result.returncode, f'Simulation or probe failed, see {log}')


def compare_taps(observed, expected):
    require(len(observed) == len(expected) and all(math.isclose(a, b, rel_tol=2e-13)
            for a, b in zip(observed, expected)), f'Unexpected taps {observed}, expected {expected}')


def stratified():
    # One crossing of a flat interface between 5 m at 1480 m/s and 7 m at
    # 1520 m/s. Find the crossing point by Snell's law, then independently
    # minimize travel time by ternary search (strictly convex here).
    def time(x):
        return math.hypot(x, 5) / 1480 + math.hypot(30 - x, 7) / 1520
    left, right = 0., 30.
    fast = None
    for step in range(60):
        x = (left + right) / 2
        if x / (1480 * math.hypot(x, 5)) < (30 - x) / (1520 * math.hypot(30 - x, 7)):
            left = x
        else:
            right = x
        if step == 29:
            fast = time(x)
    a, b = 0., 30.
    for _ in range(100):
        p, q = (2 * a + b) / 3, (a + 2 * b) / 3
        if time(p) < time(q):
            b = q
        else:
            a = p
    require(abs(time(x) - fast) < 1e-12 and abs(time(x) - time(a)) < 1e-12 and
            time(x) < time(30 * 5 / 12), 'Stratified convergence')
    return dict(crossing_m=x, delay_s=time(x), tolerance_s=1e-12)


def spatial(probe, out):
    queries = {}
    with (out / 'arrivals-v3.csv').open() as stream:
        for record in list(csv.reader(stream))[1:]:
            key = tuple(map(float, record[:8]))
            queries.setdefault(key, []).extend(map(float, record[9:]))
    require(len(queries) == 27, 'Offline ray inventory')
    withhold, errors = [], []
    for seconds in range(10800, 2592000, 21600):
        # A new departure and geometry in every interval. Check against the
        # smooth forcing before reducing it to six-hour samples.
        x = (seconds // 21600) * 3 - 155
        y = -900 + (seconds // 21600) * 7
        key = (0, 0, 10, x, y, 4, seconds, 11520)
        phase = math.sin(math.tau * seconds / 86400)
        withhold.append((key, 1500 + 2 * phase, (1 + .1 * phase) * 1e-12))
    lines = ''.join(' '.join(map(str, key)) + '\n' for key in [*queries, *(item[0] for item in withhold)])
    run(['/usr/bin/time', '-f', '%M', '-o', out / 'peak-kib.txt', probe, CHANNEL],
        out / 'probe.log', input=lines)
    output = (out / 'probe.log').read_text().splitlines()
    taps = [list(map(float, row.split()[1:])) for row in output if row.startswith('taps ')]
    require(len(taps) == len(queries) + len(withhold), 'Spatial query inventory')
    for observed, (key, expected) in zip(taps, queries.items()):
        phase = math.sin(math.tau * key[6] / 86400)
        compare_taps(observed, [*expected, (1 + .1 * phase) * 1e-12 * (11520 / key[-1]) ** 2])
    try:
        compare_taps([taps[0][0] + .001, *taps[0][1:]], taps[0])
    except ValueError:
        pass
    else:
        raise ValueError('Altered path delay escaped comparison')
    for measured, (key, speed, noise) in zip(taps[len(queries):], withhold):
        direct, surface = prepare.rays(math.hypot(key[3], key[4]), 10, 4, speed, 11520)
        errors.append((max(abs(measured[0] - direct[1]), abs(measured[2] - surface[1])),
                       max(abs(measured[1] / direct[2] - 1), abs(measured[3] / surface[2] - 1)),
                       abs(measured[4] / noise - 1)))
    delay, gain, noise = map(max, zip(*errors))
    require(delay < .00025 and gain < 1e-12 and noise < .023, 'Withheld interpolation budget')
    broken = out / 'missing.txt'
    broken.write_text(CHANNEL.read_text().replace('21600 1502 1.1000000000000002e-12\n', '', 1))
    run([probe, broken], out / 'missing.log', failure='Missing or invalid coastal profile')
    return output, dict(offline_queries=len(queries), withheld=len(withhold), max_delay_error_s=delay,
                        max_relative_gain_error=gain, max_relative_noise_error=noise,
                        peak_process_kib=int((out / 'peak-kib.txt').read_text()), stratified=stratified())


def gauges(output, out):
    samples = [(int(day), int(value)) for tag, day, value in
               (line.split() for line in output if line.startswith('gauge '))]
    with (out / 'levels.csv').open() as stream:
        records = list(csv.DictReader(stream))
    require(samples == [(i, int(row['coruna_mm'])) for i, row in enumerate(records)], 'Gauge replay')
    errors = []
    with (out / 'station-check.csv').open('w') as f:
        writer = csv.writer(f)
        writer.writerow(('seconds', 'coruna_anomaly_mm', 'vigo_anomaly_mm', 'difference_mm'))
        for (day, value), record in zip(samples, records):
            anomaly = value - prepare.STATIONS[830][1] / 31
            reference = int(record['vigo_mm']) - prepare.STATIONS[208][1] / 31
            errors.append(anomaly - reference)
            writer.writerow((day * 86400 + 43200, anomaly, reference, errors[-1]))
    return dict(days=len(samples), held_out='Vigo', rmse_mm=math.sqrt(np.mean(np.square(errors))))


def waveform(output, out):
    # Holdout specified independently of waveform_fit.py. No parameter tuning.
    rng = np.random.default_rng(430044)
    trials = 800
    cases = []
    for line in output:
        if not line.startswith('bpsk '):
            continue
        _, control, size, db, per = line.split()
        size, db, per = int(size), int(db), float(per)
        bits = size * 8
        snr = 10 ** (db / 10)
        expected = 1 - (1 - 0.5 * math.erfc(math.sqrt(snr))) ** bits
        require(abs(per - expected) < 1e-12, 'Analytic BPSK reference')
        if size in (12, 64, 50, 590) and (control == '1') == (size in (12, 64)):
            failed = 0
            for _ in range(trials // 50):
                symbols = rng.choice([-1., 1.], size=(50, bits))
                noise = rng.normal(0., math.sqrt(4 / (2 * snr)), (50, bits, 4))
                failed += int(((symbols + noise.mean(axis=2)) * symbols < 0).any(axis=1).sum())
            require(abs(failed - trials * per) <= 6 * math.sqrt(trials * per * (1 - per)) + 1,
                    f'Waveform holdout {size} bytes, {db} dB')
            cases.append(dict(control=int(control), frame_bytes=size, ebno_db=db,
                              predicted=per, trials=trials, failed=failed))
    require(len(cases) == 12 and sum(line.startswith('bpsk ') for line in output) == 207, 'BPSK inventory')
    (out / 'holdout.json').write_text(json.dumps(cases, indent=2) + '\n')
    return len(cases) * trials


def tracking(output):
    rows = [list(map(float, row.split()[1:])) for row in output if row.startswith('motion ')]
    require(len(rows) == 8, 'Motion inventory')
    # Numerical integration of the complex phasor with the known past slope.
    for row, correction in zip(rows, [0, -2, -2, 2, 0, 0, 2, 0]):
        index, _, duration, velocity, tracked, untracked = row
        for observed, slope in ((tracked, correction), (untracked, 0)):
            phase = math.tau * (velocity - slope) * 11520 / 1500 * duration
            power = abs(sum(cmath.exp(1j * phase * k / 8192) for k in range(8192)) / 8192) ** 2
            require(abs(observed - (0 if index == 4 else power)) < 1e-8, 'Causal tracking')
    return rows


def fixed_import(mode, out):
    target = out / 'imported'
    target.mkdir()
    run([ROOT / 'bin/ardora', '--' + mode, '-u', 'Cmdenv', '-f', 'generated.ini', '-c', 'GeneratedFixedReplay',
         f'--result-dir={target}', f'--*.radioMedium.datasetDirectory="{out}/fixed"'],
        target / 'run.log', cwd=HERE.parent / 'acousticmobilereplay')
    trace = [line.split() for line in (target / 'GeneratedFixedReplay-0.tlog').read_text().splitlines()]
    require([(r[0], r[4], float(r[7])) for r in trace] ==
            [(tag, f'survey-observation-{i}', 1 + 5 * i + dt) for i in range(3)
             for tag, dt in [('T', 0), ('R', .1)]], 'Directed arrival identity and time')
    gain = sum(tap[2] for tap in prepare.rays(150, 10, 10, 1500, 11520))
    vectors = (target / 'GeneratedFixedReplay-#0.vec').read_text().splitlines()
    for module, name, reference in [('wlan[0].radio', 'minSnir:vector', gain * 1e6),
                                    ('app[0]', 'packetReceived:vector(packetBytes)', 16)]:
        ids = {r.split()[1] for r in vectors if r.startswith('vector ') and
               r.split()[2:4] == ['GeneratedChannelReplay.logger.' + module, name]}
        values = [(float(r.split()[2]), float(r.split()[3])) for r in vectors if r.split() and r.split()[0] in ids]
        require([t for t, _ in values] == [1.11, 6.11, 11.11] and
                all(math.isclose(v, reference, rel_tol=1e-10) for _, v in values), name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=['release', 'debug'], required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    prepare.prepare(out)
    require(CHANNEL.read_bytes() == (out / CHANNEL.name).read_bytes(), 'Stale channel')
    probe = out / 'probe'
    flags = ['-O2', '-DNDEBUG'] if args.mode == 'release' else ['-O0', '-g', '-D_GLIBCXX_ASSERTIONS']
    run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-Isrc', *flags, HERE / 'probe.cc', '-o', probe],
        out / 'build.log')
    output, spatial_results = spatial(probe, out)
    summary = dict(mode=args.mode, spatial=spatial_results, gauges=gauges(output, out),
                   holdout_frames=waveform(output, out), tracking=tracking(output))
    fixed_import(args.mode, out)
    summary['imported_udp_bytes'] = 48
    summary['motion'] = motion.verify(args.mode, out, run)
    summary['measured_per'] = 'unqualified: no matched complete independent outcome inventory'
    (out / 'results.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(f'{args.mode} spatial and receiver controls passed')


if __name__ == '__main__':
    main()
