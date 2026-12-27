#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise the acoustic routing overlays and save evidence in a new directory."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
CASES = ('RouteValley', 'DepthVoid', 'StaleRoute', 'Departed', 'Arriving',
         'EnergyCandidates', 'EnergyReversed', 'Duplicate', 'HopBound',
         'FeedbackLoss', 'FeedbackDisabled', 'VaprCluster', 'VaprSplit',
         'LifetimeEnergy', 'LifetimeDepth', 'Payload')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=('release', 'debug'), required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    results = {}
    for case in CASES:
        command = ['ardora', '--' + args.mode, '-u', 'Cmdenv', '-f', 'omnetpp.ini', '-c', case,
                   '-r', '0', '--result-dir=' + str(output / case)]
        run = subprocess.run(command, cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        (output / (case + '.log')).write_text(run.stdout)
        require(run.returncode == 0 and 'Simulation time limit reached' in run.stdout and
                'Calling finish()' in run.stdout, case + ': run failed; see log')
        sca, = (output / case).glob('*.sca')
        vec, = (output / case).glob('*.vec')
        metrics = {f'{int(node) + 1}.{name}': float(value) for node, name, value in re.findall(
            r'^scalar (?:OceanAccess|PayloadNetwork)\.peer\[(\d+)\]\.app\[0\] (\w+) (\S+)', sca.read_text(), re.M)}
        transmissions = []
        for time, node, contents in re.findall(r'^ROUTING tx ([\d.]+) (\d+) (.+)$', run.stdout, re.M):
            parts = contents.split()
            if parts[0] == 'D':
                transmissions.append({'time': float(time), 'node': int(node), 'origin': int(parts[2]),
                                      'sequence': int(parts[3]), 'budget': int(parts[4]), 'ratio': float(parts[5]),
                                      'candidates': list(map(int, parts[7:7 + int(parts[6])]))})
                require(int(parts[6]) == len(transmissions[-1]['candidates']), case + ': candidate count')
        vector = vec.read_text()
        ids = {int(index): int(node) + 1 for index, node in re.findall(
            r'^vector (\d+) OceanAccess\.peer\[(\d+)\]\.energyStorage residualEnergyCapacity:vector', vector, re.M)}
        exhausted = {}
        for index, _, time, value in re.findall(r'^(\d+)\s+(\d+)\s+([\d.]+)\s+(\S+)$', vector, re.M):
            node = ids.get(int(index))
            if node in (2, 3) and float(value) <= 0 and str(node) not in exhausted:
                exhausted[str(node)] = float(time)
        results[case] = {'metrics': metrics, 'data': transmissions, 'firstExhaustionS': exhausted}
        if case == 'Payload':
            require(re.search(r'^scalar PayloadNetwork\.probe payloadsReceived 3$', sca.read_text(), re.M),
                    'payload probe did not receive all three byte-exact packets')
    def metric(case, node, name):
        return results[case]['metrics'].get(f'{node}.{name}')
    def source(case):
        return [x for x in results[case]['data'] if x['node'] == 1]
    require(metric('Payload', 4, 'delivered') == 3 and
            [x['node'] for x in results['Payload']['data']] == [1, 2, 3] * 3, 'payload multihop path')
    require(metric('RouteValley', 4, 'delivered') == 2 and
            [x['node'] for x in results['RouteValley']['data']] == [1, 2, 3, 1, 2, 3], 'valley path')
    for case in ('DepthVoid', 'StaleRoute', 'Departed', 'HopBound'):
        require(metric(case, 4, 'delivered') == 0, case + ': unexpected delivery')
    require(metric('Arriving', 4, 'delivered') == 1 and metric('Arriving', 1, 'noRoute') == 1,
            'moving relay did not restore connectivity')
    for case, best, other in [('EnergyCandidates', 3, 2), ('EnergyReversed', 2, 3)]:
        require(metric(case, 4, 'delivered') == 2 and source(case)[0]['candidates'][0] == best and
                metric(case, other, 'suppressed') == 2, case + ': ranking or suppression')
    require(metric('Duplicate', 2, 'duplicates') == 2 and metric('Duplicate', 4, 'delivered') == 2,
            'duplicates were not suppressed')
    require(len(source('VaprCluster')[0]['candidates']) == 2 and len(source('VaprSplit')[0]['candidates']) == 1,
            'two-hop cluster control')
    require(metric('FeedbackLoss', 4, 'feedbackSent') > 0 and metric('FeedbackLoss', 1, 'feedbackReceived') > 0 and
            any(x['ratio'] < 1 for x in source('FeedbackLoss')) and
            metric('FeedbackDisabled', 4, 'feedbackSent') == 0 and
            all(x['ratio'] == 1 for x in source('FeedbackDisabled')) and
            metric('FeedbackLoss', 2, 'forwarded') == 1 and metric('FeedbackDisabled', 2, 'forwarded') == 0,
            'feedback control')
    for case in ('LifetimeEnergy', 'LifetimeDepth'):
        require(len(results[case]['firstExhaustionS']) == 2 and metric(case, 1, 'generated') == 180,
                case + ': lifetime run did not exhaust both relay batteries')
        results[case]['networkLifetimeS'] = min(results[case]['firstExhaustionS'].values())
    invalid = subprocess.run(['ardora', '--' + args.mode, '-u', 'Cmdenv', '-f', 'omnetpp.ini',
                              '-c', 'RouteValley', '-r', '0', '--result-dir=' + str(output / 'InvalidHold'),
                              '--**.app[0].holdSlot=0s'],
                             cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    (output / 'InvalidHold.log').write_text(invalid.stdout)
    require(invalid.returncode != 0 and 'Invalid OceanRouting parameters' in invalid.stdout, 'invalid hold accepted')
    for case, message in [('PayloadOversize', 'payload exceeds 192 bytes'),
                          ('PayloadSmallMtu', 'frame exceeds interface MTU')]:
        run = subprocess.run(['ardora', '--' + args.mode, '-u', 'Cmdenv', '-f', 'omnetpp.ini',
                              '-c', case, '-r', '0', '--result-dir=' + str(output / case)],
                             cwd=HERE, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True)
        (output / (case + '.log')).write_text(run.stdout)
        require(run.returncode != 0 and message in run.stdout, case + ': invalid payload accepted')
    library = ROOT / 'src' / ('libARDORA_dbg.so' if args.mode == 'debug' else 'libARDORA.so')
    result = {'mode': args.mode, 'seed': 0, 'library_sha256': hashlib.sha256(library.read_bytes()).hexdigest(),
              'cases': results}
    (output / 'results.json').write_text(json.dumps(result, indent=2) + '\n')
    print('All routing cases passed:', output)
    print('First relay exhaustion (s):', {case: results[case]['networkLifetimeS']
                                        for case in ('LifetimeEnergy', 'LifetimeDepth')})


if __name__ == '__main__':
    main()
