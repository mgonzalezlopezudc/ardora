#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run matched packet-level acoustic profiles and explicit recovery controls."""
import argparse
import csv
import shlex
import subprocess
from decimal import Decimal
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SENSORS = ('sensorA', 'sensorB')
PREFIX = 'AcousticAccessComparison.'


def scalars(path):
    values = {}
    for line in path.read_text().splitlines():
        if line.startswith('scalar '):
            _, module, name, value = shlex.split(line)
            if module.startswith(PREFIX):
                values[module[len(PREFIX):], name] = Decimal(value)
    return values


def value(data, node, key):
    return data[(node + '.app[0]', key)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=('release', 'debug'), required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        raise ValueError(f'output must be an empty directory: {out}')
    ini = HERE / 'omnetpp.ini'

    def run(profile, case, overrides=()):
        target = out / (profile + '-' + case)
        target.mkdir()
        command = [str(ROOT / 'bin/ardora'), '--' + args.mode, '-u', 'Cmdenv',
                   '-f', str(ini), '-c', 'Observatory' + profile, '-r', '0',
                   '--result-dir=' + str(target), *overrides]
        with (target / 'run.log').open('w') as log:
            subprocess.run(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        paths = list(target.glob('*.sca'))
        if len(paths) != 1:
            raise ValueError(f'{target}: expected exactly one scalar file')
        log = (target / 'run.log').read_text()
        if 'Simulation time limit reached' not in log:
            raise ValueError(f'{target}: unexpected termination')
        return scalars(paths[0])

    executable = out / 'reduced'
    flags = ['-O3'] if args.mode == 'release' else ['-O0', '-g', '-D_GLIBCXX_ASSERTIONS']
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', *flags, '-I', str(ROOT / 'src'),
                    str(HERE / 'reduced.cc'), '-o', str(executable)], check=True)
    reduced = {}
    for line in subprocess.check_output([str(executable)], text=True).splitlines():
        mac, delivered, max_delay = line.split(',')
        reduced[int(mac)] = int(delivered), max_delay

    rows = []
    for mac, profile in enumerate(('Tone', 'Distance', 'Fama')):
        data = run(profile, 'nominal')
        offered = sum(int(value(data, node, 'offered')) for node in SENSORS)
        ack = sum(int(value(data, node, 'acknowledged')) for node in SENSORS)
        delivered = int(value(data, 'sink', 'delivered'))
        attempts = sum(int(value(data, node, 'attempts')) for node in SENSORS)
        retries = sum(int(value(data, node, 'retries')) for node in SENSORS)
        failed = sum(int(value(data, node, 'failed')) for node in SENSORS)
        overflow = sum(int(value(data, node, 'overflow')) for node in SENSORS)
        queued = sum(int(value(data, node, 'queued')) for node in SENSORS)
        if offered != 6 or offered != ack + failed + overflow + queued or ack > delivered or delivered > offered:
            raise ValueError(f'{profile}: accounting mismatch')
        if ack != 6 or delivered != 6 or queued or failed or overflow:
            raise ValueError(f'{profile}: nominal service did not drain successfully')
        maximum = max(value(data, node, 'readingDelay:max') for node in SENSORS)
        rows.append((mac, offered, delivered, ack, str(maximum), attempts, retries,
                     int(value(data, 'sink', 'duplicates')), failed, overflow, queued,
                     reduced[mac][0], reduced[mac][1]))

        single = ['--*.sensorA.app[0].offerCount=1', '--*.sensorB.app[0].offerCount=0']
        lost = run(profile, 'lost-ack', [*single, '--*.sensorA.app[0].dropFirstAck=true'])
        if not (value(lost, 'sink', 'delivered') == 1 and value(lost, 'sink', 'duplicates') >= 1 and
                value(lost, 'sensorA', 'acknowledged') == 1 and value(lost, 'sensorA', 'retries') >= 1 and
                value(lost, 'sensorA', 'queued') == 0):
            raise ValueError(f'{profile}: lost ACK recovery failed')
        exhausted = run(profile, 'exhausted', [*single, '--*.sensorA.app[0].dropAllAck=true',
                                              '--*.sensorA.app[0].maxAttempts=2'])
        if not (value(exhausted, 'sink', 'delivered') == 1 and value(exhausted, 'sensorA', 'failed') == 1 and
                value(exhausted, 'sensorA', 'attempts') == 2 and value(exhausted, 'sensorA', 'queued') == 0):
            raise ValueError(f'{profile}: retry exhaustion failed')
        if mac == 1:
            lost_cts = run(profile, 'lost-cts', [*single, '--*.sensorA.app[0].dropFirstCts=true'])
            if not (value(lost_cts, 'sink', 'delivered') == 1 and value(lost_cts, 'sensorA', 'acknowledged') == 1 and
                    value(lost_cts, 'sensorA', 'retries') >= 1 and value(lost_cts, 'sink', 'cts') >= 2):
                raise ValueError('distance: lost CTS recovery failed')
            warning = run(profile, 'hidden-terminal', ['--*.sensor*.app[0].offerCount=1',
                          '--*.sensorB.app[0].firstOffer=1.8s', '--*.sensorB.app[0].deferOverheard=false',
                          '--**.app[0].maxPropagation=1s', '--**.app[0].minHandshake=1.8s'])
            if not (value(warning, 'sink', 'warnings') >= 1 and
                    value(warning, 'sensorA', 'warningsReceived') >= 1 and
                    value(warning, 'sink', 'delivered') == 2 and
                    value(warning, 'sensorA', 'acknowledged') == 1 and
                    value(warning, 'sensorB', 'acknowledged') == 1):
                raise ValueError('distance: warning recovery failed')
    with (out / 'results.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('mac', 'offered', 'delivered', 'acknowledged', 'max_delay_s', 'attempts', 'retries',
                         'duplicates', 'failed', 'overflow', 'queued', 'reduced_delivered', 'reduced_max_delay_s'))
        writer.writerows(rows)
    print((out / 'results.csv').read_text(), end='')


if __name__ == '__main__':
    main()
