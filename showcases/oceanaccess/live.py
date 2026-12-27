#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run and check the bounded live acoustic experiments in a fresh directory."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
CASES = ('LiveSync', 'LiveMoving', 'LiveLost', 'LiveWake', 'LiveReserved',
         'LiveNoGrant', 'LiveWakeSeparate', 'LiveNoSchedule', 'LiveNoAck', 'LiveRoute', 'LiveDuplicate', 'LiveDepth', 'LiveStale', 'LiveEnergy', 'LiveLowEnergy')


def require(value, message):
    if not value:
        raise ValueError(message)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mode', choices=('release', 'debug'), required=True)
    p.add_argument('--output', type=Path, required=True)
    args = p.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    results = {}
    for case in CASES:
        command = ['ardora', '--' + args.mode, '-u', 'Cmdenv', '-f', 'live.ini', '-c', case,
                   '-r', '0', '--result-dir=' + str(output / case)]
        run = subprocess.run(command, cwd=Path(__file__).parent, text=True, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT)
        (output / (case + '.log')).write_text(run.stdout)
        require(run.returncode == 0 and 'Simulation time limit reached' in run.stdout and
                'Calling finish()' in run.stdout, case + ': run failed')
        sca, = (output / case).glob('*.sca')
        vec, = (output / case).glob('*.vec')
        vectors = vec.read_text()
        radio_ids = {index: int(node) + 1 for index, node in re.findall(
            r'^vector (\d+) OceanAccess\.peer\[(\d+)\].* transmissionState:vector ', vectors, re.M)}
        starts = sorted((round(float(t) * 1e9), radio_ids[index]) for index, t in re.findall(
            r'^(\d+)\s+\d+\s+([.\d]+)\s+2$', vectors, re.M) if index in radio_ids)
        submitted = sorted((round(float(t) * 1e9), int(node)) for t, node in re.findall(
            r'^OCEAN tx ([\d.]+) (\d+) ', run.stdout, re.M))
        require(starts == submitted, case + ': radio transmission starts differ from submissions')
        metrics = {(int(node) + 1, name): float(value) for node, name, value in re.findall(
            r'^scalar OceanAccess\.peer\[(\d+)\]\.app\[0\] (\w+) (\S+)', sca.read_text(), re.M)}
        frames = [tuple(map(int, (peer, kind, dest, a))) for peer, kind, dest, a in re.findall(
            r'^OCEAN tx [\d.]+ (\d+) (\d+) (\d+) (\d+)', run.stdout, re.M)]
        if case == 'LiveDuplicate':
            received = re.findall(r'^OCEAN rx [\d.]+ 2 10 1 2 (\d+) ', run.stdout, re.M)
            forwarded = [seq for p, k, dest, seq in frames if (p, k, dest) == (2, 10, 3)]
            require(received == ['1', '1', '2'] and forwarded == [1, 2], 'duplicate must reach the relay')
        if case == 'LiveLost':
            require(re.findall(r'^OCEAN rx [\d.]+ 2 3 1 2 (\d+) ', run.stdout, re.M) == ['1', '2'],
                    'both replies must arrive before local filtering')
        results[case] = {'metrics': {f'{node}.{name}': value for (node, name), value in metrics.items()},
                         'frames': frames}
    def metric(case, node, key): return results[case]['metrics'].get(f'{node}.{key}')
    def data(case): return [(p, d) for p, k, d, _ in results[case]['frames'] if k in (10, 14)]
    for c in ('LiveSync', 'LiveMoving'):
        require(metric(c, 2, 'replies') == 2, c + ': missing replies')
        require(abs(metric(c, 2, 'holdoutError')) < (1e-6 if c == 'LiveSync' else 1e-4), c + ': clock error')
    require(metric('LiveLost', 2, 'replies') == 0 and metric('LiveLost', 2, 'holdoutError') is None, 'loss fit')
    require(metric('LiveWake', 1, 'accepted') == 0 and len(data('LiveWake')) == 4, 'collision')
    require(metric('LiveWakeSeparate', 1, 'accepted') == 4, 'separate wake')
    require(all(metric('LiveWake', n, 'schedules') == 2 for n in (2, 3)), 'wake announcements')
    require(not data('LiveNoSchedule') and all(metric('LiveNoSchedule', n, 'schedules') == 0 for n in (2, 3)), 'missing wake schedule')
    require(metric('LiveReserved', 1, 'grants') == 4 and metric('LiveReserved', 1, 'accepted') == 4, 'reservation')
    require(all(metric('LiveReserved', n, 'acknowledgements') == 2 for n in (2, 3)), 'data acknowledgements')
    require(metric('LiveNoAck', 1, 'accepted') == 4 and
            all(metric('LiveNoAck', n, 'ackTimeouts') == 2 for n in (2, 3)), 'missing acknowledgements')
    require(metric('LiveNoGrant', 1, 'grants') == 0 and not data('LiveNoGrant') and
            metric('LiveNoGrant', 2, 'timeouts') == 2 and metric('LiveNoGrant', 3, 'timeouts') == 2, 'grant loss')
    require(data('LiveRoute') == [(1, 2), (2, 3), (3, 4)] * 2 and metric('LiveRoute', 4, 'delivered') == 2, 'rank path')
    require(data('LiveDuplicate') == [(1, 2), (2, 3), (3, 4), (1, 2), (1, 2), (2, 3), (3, 4)] and
            metric('LiveDuplicate', 4, 'delivered') == 2, 'duplicate suppression')
    require([metric('LiveStale', n, 'rank') for n in range(1, 5)] == [3, 2, 1, 0], 'rank never acquired')
    for c in ('LiveDepth', 'LiveStale'):
        require(not data(c) and metric(c, 4, 'delivered') == 0, c + ': unexpected forwarding')
    require(data('LiveEnergy') == [(2, 1), (1, 3), (3, 4)] * 2 and metric('LiveEnergy', 4, 'delivered') == 2, 'energy path')
    require(data('LiveLowEnergy') == [(2, 3), (3, 4)] * 2 and metric('LiveLowEnergy', 4, 'delivered') == 2, 'low energy path')
    for node in range(1, 5):
        first = metric('LiveEnergy', node, 'firstEnergyJ')
        final = metric('LiveEnergy', node, 'finalEnergyJ')
        advertisements = [a for p, k, _, a in results['LiveEnergy']['frames'] if p == node and k == 7]
        require(0 < final < first and advertisements and ((advertisements[0] >> 8) & 65535) == int(first * 100),
                f'peer {node}: energy advertisement or depletion')
    library = ROOT / 'src' / ('libARDORA_dbg.so' if args.mode == 'debug' else 'libARDORA.so')
    result = {'mode': args.mode, 'seed': 0, 'library_sha256': hashlib.sha256(library.read_bytes()).hexdigest(),
              'cases': results}
    (output / 'results.json').write_text(json.dumps(result, indent=2) + '\n')
    print('All live cases passed:', output)


if __name__ == '__main__':
    main()
