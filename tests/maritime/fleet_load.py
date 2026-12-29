# SPDX-License-Identifier: LGPL-3.0-or-later
"""Measure a factorial DTN workload and compare repeated runs against a matched reference."""
import argparse
import hashlib
from itertools import product
import json
from pathlib import Path
import os
import platform
import re
from statistics import median
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
SCENARIO = ROOT / 'showcases/dtncollection/scaling'
GRID = tuple(product((4, 16), (1, 4), (2, 12)))


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(scalars, active, records):
    """Check all senders and receivers independently, including silent pairs."""
    data = {}
    for line in scalars.splitlines():
        if line.startswith('scalar ') and ('.endpoint ' in line or '.agent ' in line):
            _, module, key, value = line.split()
            require((module, key) not in data, 'Repeated scalar')
            data[module, key] = float(value)
    require({k[0] for k in data} == {f'FleetLoad.{side}[{i}].app[0].{part}'
            for i in range(active) for side in ('vessel', 'shore') for part in ('agent', 'endpoint')},
            'Active host mismatch')
    peaks = []
    for i in range(active):
        sender = f'FleetLoad.vessel[{i}].app[0]'
        sink = f'FleetLoad.shore[{i}].app[0]'
        for module, name, expected in [
            (sender + '.agent', 'accepted', 2 * records),
            (sender + '.agent', 'udpSubmitted', 2 * records),
            (sink + '.agent', 'delivered', 2 * records),
            (sink + '.endpoint', 'recoveredRecords', records),
            (sink + '.endpoint', 'reconstructedBytes', 8 * records),
        ]:
            require(data.get((module, name)) == expected, f'{module} {name} expected {expected}')
        for index in range(records):
            require(data.get((sink + '.endpoint', f'record{index}ReceivedMask')) == 3, 'Missing data symbol')
        peaks.append(int(data[sender + '.agent', 'peakStoredBytes']))
    require(len(set(peaks)) == 1 and peaks[0] > 0, 'Inconsistent queue size')
    return peaks[0]


def run_one(directory, config, mode):
    vessels, active, records = config
    directory.mkdir()
    batch = '|'.join(f'{index:08d}' for index in range(records))
    command = [str(ROOT / 'bin/ardora'), '--' + mode, '-u', 'Cmdenv', '-f', 'omnetpp.ini',
               f'--result-dir={directory}', f'--*.vessels={vessels}', f'--*.active={active}',
               f'--**.app[0].endpoint.codedBatch="{batch}"']
    with (directory / 'run.log').open('w') as stream:
        start = time.perf_counter()
        subprocess.run(['/usr/bin/time', '-f', '%U %S %M', '-o', str(directory / 'resources'), *command],
                       cwd=SCENARIO, stdout=stream, stderr=subprocess.STDOUT, check=True,
                       env=dict(os.environ, LC_ALL='C'))
        elapsed = time.perf_counter() - start
    user, system, rss = (directory / 'resources').read_text().split()
    events = re.findall(r'Simulation time limit reached .*event #(\d+)', (directory / 'run.log').read_text())
    require(len(events) == 1, 'Missing or repeated simulation end')
    sca, = directory.glob('*.sca')
    values = sca.read_text()
    require(f'config *.vessels {vessels}\n' in values, 'Wrong fleet configuration')
    stored = verify(values, active, records)
    return dict(elapsed_s=elapsed, cpu_s=float(user) + float(system), rss_kib=int(rss),
                events=int(events[0]), stored_per_sender_B=stored)


def summarize(rows):
    require(len(rows) >= 3, 'Need at least three measured repetitions')
    summary = {}
    for key in ('events', 'stored_per_sender_B'):
        require(len({row[key] for row in rows}) == 1, f'Nonrepeatable {key}')
        summary[key] = rows[0][key]
    for key in ('elapsed_s', 'cpu_s', 'rss_kib'):
        samples = [row[key] for row in rows]
        require(all(x > 0 for x in samples), f'Invalid {key}')
        center = median(samples)
        summary[key] = center
        summary[key + '_mad'] = median(abs(x - center) for x in samples)
    return summary


def compare(current, baseline):
    require(current['workload'] == baseline['workload'], 'Inputs, host or build mode differ')
    require(current['samples'].keys() == baseline['samples'].keys() and current['samples'], 'Incomplete grid')
    findings = []
    for case, rows in current['samples'].items():
        now, old = summarize(rows), summarize(baseline['samples'][case])
        for key in ('events', 'stored_per_sender_B'):
            require(now[key] == old[key], f'{case} changed {key}')
        for key in ('elapsed_s', 'cpu_s', 'rss_kib'):
            # A review threshold, not a significance test. Widen it for noisy reference samples.
            margin = max(0.10 * old[key], 4 * old[key + '_mad'])
            if now[key] > old[key] + margin:
                findings.append(dict(case=case, metric=key, reference=old[key], observed=now[key], margin=margin))
    return findings


def benchmark(folder, mode, repeat):
    require(repeat >= 3, 'Use at least three repetitions')
    folder.mkdir(parents=True)
    lib = 'libARDORA' + ('_dbg' if mode == 'debug' else '') + '.so'
    files = [Path(__file__).resolve(), SCENARIO / 'omnetpp.ini', SCENARIO / 'FleetLoad.ned',
             SCENARIO.parent / 'DtnCollection.ned', ROOT / 'bin/ardora']
    workload = dict(mode=mode, seed=0, workers=1, repeat=repeat, platform=platform.platform(),
                    cpu=next(line.split(':', 1)[1].strip() for line in Path('/proc/cpuinfo').read_text().splitlines()
                             if line.startswith('model name')),
                    inet=digest(Path(os.environ['INET_ROOT']) / 'src' / lib.replace('ARDORA', 'INET')),
                    inputs={str(path.relative_to(ROOT)): digest(path) for path in files})
    report = dict(workload=workload, library=digest(ROOT / 'src' / lib), samples={})
    # Alternate forward and reverse order so a slow machine warm-up cannot always penalize the same cell.
    for trial in range(repeat + 1):
        for config in (GRID if trial % 2 == 0 else reversed(GRID)):
            key = '-'.join(map(str, config))
            row = run_one(folder / f'{key}-{trial}', config, mode)
            if trial:
                report['samples'].setdefault(key, []).append(row)
    report['summary'] = {key: summarize(rows) for key, rows in report['samples'].items()}
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--mode', choices=['release', 'debug'], default='release')
    parser.add_argument('--repeat', type=int, default=5)
    parser.add_argument('--baseline', type=Path)
    parser.add_argument('--enforce', action='store_true')
    args = parser.parse_args()
    if args.enforce and not args.baseline:
        parser.error('--enforce requires --baseline')
    result = benchmark(args.output.resolve(), args.mode, args.repeat)
    if args.baseline:
        result['alerts'] = compare(result, json.loads(args.baseline.read_text()))
    (args.output / 'fleet.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result.get('alerts', [])))
    if args.enforce and result['alerts']:
        raise SystemExit(1)
