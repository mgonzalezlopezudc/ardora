#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run common acoustic workloads; retain complete per-run OMNeT++ evidence."""
import argparse
import concurrent.futures
import csv
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

APP = ROOT / 'src/ardora/applications/observatoryviimac'
PLUGIN = HERE / 'plugin'
PROFILES = ('Aloha', 'Distance', 'Tone', 'Fama', 'Tdma', 'Rmac', 'Uwan')
HORIZON = 600.0
DEADLINE = 30.0
CASES = {
    'baseline': [],
    'load': ['--*.sensor*.app[0].interval=1s', '--*.sensor*.app[0].offerCount=12'],
    'burst': ['--*.sensor*.app[0].interval=0.1s', '--*.sensor*.app[0].offerCount=8', '--*.sensorB.app[0].firstOffer=30s'],
    'nearfar': ['--*.sensorA.mobility.initialX=-10m', '--*.sensorB.mobility.initialX=75m'],
    'moving': ['--*.sensorB.mobility.typename=LinearMobility', '--*.sensorB.mobility.speed=0.1mps', '--*.sensorB.mobility.initialMovementHeading=0deg'],
    'hidden': ['--*.sensorA.mobility.initialX=-70m', '--*.sensorB.mobility.initialX=70m', '--*.sensor*.mobility.initialZ=0m', '--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-60dBm'],
}


def parse_scalars(path):
    values = {}
    for line in path.read_text().splitlines():
        if line.startswith('scalar '):
            _, module, key, value = shlex.split(line)
            values[module.removeprefix('AcousticAccessComparison.'), key] = float(value)
    return values


def parse_vectors(path):
    vectors, samples = {}, {}
    with path.open() as stream:
        for line in stream:
            if line.startswith('vector '):
                _, number, module, name, *_ = shlex.split(line)
                if name in ('readingDelay:vector', 'receiptDelay:vector') or (name == 'powerConsumption:vector' and module.endswith('radio.energyConsumer')):
                    vectors[int(number)] = (module, name)
                    samples[int(number)] = []
            elif line and line[0].isdigit():
                parts = line.split()
                number = int(parts[0])
                if number in vectors:
                    samples[number].append((float(parts[2]), float(parts[3])))
    delays, receipts, joules = [], [], 0.0
    for number, (module, name) in vectors.items():
        data = samples[number]
        if name == 'readingDelay:vector':
            if '.sensor' in module:
                delays.extend(v for _, v in data)
        elif name == 'receiptDelay:vector':
            if '.sink.' in module:
                receipts.extend(v for _, v in data)
        else:
            if not data or data[0][0] != 0:
                raise ValueError(f'{path}: missing initial radio power for {module}')
            previous_time, power = data[0]
            for time, next_power in data[1:]:
                if time < previous_time or time > HORIZON:
                    raise ValueError(f'{path}: invalid power timestamp')
                joules += power * (time - previous_time)
                previous_time, power = time, next_power
            joules += power * (HORIZON - previous_time)
    if len([v for _, v in vectors.values() if v == 'powerConsumption:vector']) < 3:
        raise ValueError(f'{path}: missing radio power vectors')
    return delays, receipts, joules


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--mode', choices=('release', 'debug'), default='release')
    add_jobs(parser)
    parser.add_argument('--seeds', type=int, default=3)
    parser.add_argument('--profiles', nargs='+', choices=PROFILES, default=PROFILES)
    parser.add_argument('--cases', nargs='+', choices=tuple(CASES), default=tuple(CASES))
    args = parser.parse_args()
    if args.seeds < 1:
        parser.error('seeds must be positive')
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        parser.error('output directory must be empty')
    inet = Path(os.environ['INET_ROOT'])
    omnet = Path(shutil.which('opp_run')).resolve().parent.parent
    suffix = '_dbg' if args.mode == 'debug' else ''
    library = out / ('libObviiMac' + suffix + '.so')
    compile_cmd = ['c++', '-std=c++17', '-fPIC', '-shared', '-O0' if suffix else '-O2',
                   *([] if suffix else ['-DNDEBUG']), '-I' + str(ROOT/'src'), '-I' + str(inet/'src'),
                   '-I' + str(omnet/'include'), *map(str, (PLUGIN/'ReadingService.cc', PLUGIN/'UwanIpv4.cc')),
                   '-o', str(library), '-L'+str(ROOT/'src'), '-lARDORA'+suffix,
                   '-L'+str(inet/'src'), '-lINET'+suffix]
    with (out/'build.log').open('w') as stream:
        subprocess.run(compile_cmd, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT, check=True)
    sources = [*PLUGIN.glob('*.cc'), *APP.glob('*.ned'), HERE/'omnetpp.ini', HERE/'benchmark.py']
    manifest = {'mode': args.mode, 'inet': str(inet), 'omnet': str(omnet), 'horizon_s': HORIZON,
                'deadline_s': DEADLINE, 'compile': compile_cmd, 'sha256': {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}}
    (out/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')

    def run(item):
        profile, case, seed = item
        target = out / f'{profile}-{case}-{seed}'
        target.mkdir()
        cmd = [str(ROOT/'bin/ardora'), '--'+args.mode, '-l', str(out/'ObviiMac'), '-u', 'Cmdenv',
               '-f', str(HERE/'omnetpp.ini'), '-c', 'Vii'+profile, '-r', '0',
               '--seed-set='+str(seed), '--result-dir='+str(target), *CASES[case]]
        (target/'command.json').write_text(json.dumps(cmd, indent=2)+'\n')
        with (target/'run.log').open('w') as log:
            subprocess.run(cmd, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        if 'Simulation time limit reached' not in (target/'run.log').read_text():
            raise ValueError(f'{target}: simulation did not reach its horizon')
        scalar_files, vector_files = list(target.glob('*.sca')), list(target.glob('*.vec'))
        if len(scalar_files) != 1 or len(vector_files) != 1:
            raise ValueError(f'{target}: expected exactly one scalar and vector file')
        v = parse_scalars(scalar_files[0])
        def get(node, name): return int(v[(node+'.app[0]', name)])
        def total(name): return sum(get(n, name) for n in ('sensorA', 'sensorB'))
        offered, ack, failed, overflow, queued = (total(n) for n in ('offered', 'acknowledged', 'failed', 'overflow', 'queued'))
        delivered = get('sink', 'delivered')
        if offered != ack + failed + overflow + queued or not ack <= delivered <= offered:
            raise ValueError(f'{target}: inconsistent identity or queue accounting')
        delays, receipts, joules = parse_vectors(vector_files[0])
        if len(delays) != ack:
            raise ValueError(f'{target}: acknowledgment-delay count mismatch')
        if len(receipts) != delivered:
            raise ValueError(f'{target}: unique receipt-delay count mismatch')
        counts = [get(n, 'acknowledged') for n in ('sensorA', 'sensorB')]
        delivery_counts = [get('sink', 'deliveredSensorA'), get('sink', 'deliveredSensorB')]
        if sum(delivery_counts) != delivered:
            raise ValueError(f'{target}: per-sender delivery count mismatch')
        jain_delivery = sum(delivery_counts)**2 / (2 * sum(c*c for c in delivery_counts)) if any(delivery_counts) else None
        jain = sum(counts)**2 / (2 * sum(c*c for c in counts)) if any(counts) else None
        return dict(profile=profile, case=case, seed=seed, offered=offered, delivered=delivered,
                    delivered_by_deadline=sum(d <= DEADLINE for d in receipts),
                    receipt_delay_mean_s=sum(receipts)/len(receipts) if receipts else None,
                    receipt_delay_max_s=max(receipts) if receipts else None,
                    delivered_sensor_a=delivery_counts[0], delivered_sensor_b=delivery_counts[1], jain_delivery=jain_delivery,
                    acknowledged=ack, ack_by_deadline=sum(d <= DEADLINE for d in delays),
                    ack_delay_mean_s=sum(delays)/len(delays) if delays else None,
                    ack_delay_max_s=max(delays) if delays else None, attempts=total('attempts'),
                    retries=total('retries'), failed=failed, overflow=overflow, queued=queued,
                    duplicates=get('sink', 'duplicates'), ack_sensor_a=counts[0], ack_sensor_b=counts[1],
                    jain_ack=jain, radio_j=joules)

    items = [(p, c, seed) for p in args.profiles for c in args.cases for seed in range(args.seeds)]
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        rows = list(pool.map(run, items))
    with (out/'results.csv').open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys(), lineterminator='\n')
        writer.writeheader(); writer.writerows(rows)
    print(f'{len(rows)} runs: {out / "results.csv"}')


if __name__ == '__main__':
    main()
