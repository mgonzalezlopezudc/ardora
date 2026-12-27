#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run paired live controls and verify their observable results."""
import argparse
import csv
import hashlib
import json
import math
import re
from pathlib import Path
import struct
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def run(root, mode, ini, case, horizon):
    out = root / case
    out.mkdir()
    command = ['ardora', '--' + mode, '-f', ini, '-u', 'Cmdenv', '-c', case, '-r', '0', f'--result-dir={out}']
    with (out / 'run.log').open('w') as stream:
        subprocess.run(command, cwd=HERE, stdout=stream, stderr=subprocess.STDOUT, check=True)
    assert f'Simulation time limit reached -- at t={horizon}s' in (out / 'run.log').read_text()
    scalars, vectors, ids = {}, {}, {}
    for line in next(out.glob('*.sca')).read_text().splitlines():
        match = re.fullmatch(r'scalar (\S+) (?:"([^"]+)"|(\S+)) (\S+)', line)
        if match:
            try:
                scalars[match[1].split('.', 1)[1], match[2] or match[3]] = float(match[4])
            except ValueError:
                pass
    for line in next(out.glob('*.vec')).read_text().splitlines():
        parts = line.split()
        if parts and parts[0] == 'vector':
            key = parts[2].split('.', 1)[1], parts[3].split(':')[0]
            ids[parts[1]] = key
            vectors[key] = []
        elif parts and parts[0].isdigit():
            vectors[ids[parts[0]]].append((float(parts[2]), float(parts[3])))
    return out, scalars, vectors


def values(vectors, module, name):
    return [v for _, v in vectors[module, name]]


def main():
    if not __debug__:
        raise SystemExit("Run this checker without Python optimization so that all assertions execute.")
    parser = argparse.ArgumentParser()
    parser.add_argument('--mode', choices=['release', 'debug'], required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    root = args.output.resolve()
    root.mkdir(parents=True, exist_ok=True)
    report = {}
    for case in ('MovingAnchor', 'MovingAnchorCoplanar'):
        _, _, v = run(root, args.mode, 'localization.ini', case, 9)
        assert v['anchor[0].mobility', 'waypointReached'] == [(5.5, 1)]
        mod = 'vehicle.app[0]'
        axes = [v[mod, 'estimate' + axis] for axis in 'XYZ']
        if case == 'MovingAnchor':
            assert all(len(a) == 14 for a in axes)
            assert all([t for t, _ in a] == [t for t, _ in axes[0]] for a in axes)
            error = max(math.dist([a[i][1] for a in axes], (8, 12, -18)) for i in range(len(axes[0])))
            assert error < 2e-6
            assert values(v, mod, 'estimateValid') == [1]
            report[case] = {'fixes': len(axes[0]), 'max_error_m': error}
        else:
            assert not any(axes) and not values(v, mod, 'estimateValid')
            report[case] = {'fixes': 0}
    for case in ('Connected', 'Partitioned', 'ShortAge', 'Loss'):
        _, s, v = run(root, args.mode, 'neighbours.ini', case, 12)
        station = []
        for i in range(3):
            mod = f'station[{i}].app[0]'
            coverage = values(v, mod, 'coverage')
            sums = values(v, mod, 'sum')
            assert coverage and len(coverage) == len(sums)
            assert all(1 <= n <= 3 for n in coverage)
            assert all(total == 62 for total, n in zip(sums, coverage) if n == 3)
            if case == 'Connected':
                assert coverage[-1] == 3 and sums[-1] == 62
                assert s[mod, 'packets received'] > 0
            elif case == 'Partitioned':
                assert set(coverage) == {1} and set(sums) == {[10, 22, 30][i]}
                assert s[mod, 'packets received'] == 0
            elif case == 'ShortAge':
                assert max(coverage) == 2
            else:
                assert coverage[-1] == 3
                assert any(7 <= t <= 9 and value < 3 for t, value in v[mod, 'coverage'])
                assert s[mod, 'packets received'] < report['Connected'][i]['received']
            # Independent reference field: piecewise linear through (0,10),
            # (10,22), (20,30). The unsensed points are 5 m and 15 m.
            field_coverage = v[mod, 'fieldCoverage']
            valid = [v[mod, 'fieldValid0'], v[mod, 'fieldValid1']]
            estimates = [v[mod, 'fieldEstimate0'], v[mod, 'fieldEstimate1']]
            assert len(field_coverage) == len(coverage)
            assert all([t for t, _ in vv] == [t for t, _ in field_coverage] for vv in valid)
            assert all(n == valid[0][j][1] + valid[1][j][1]
                       for j, (_, n) in enumerate(field_coverage))
            errors = []
            for k, expected in enumerate((16, 26)):
                assert [t for t, _ in estimates[k]] == [t for t, flag in valid[k] if flag == 1]
                assert all(flag in (0, 1) for _, flag in valid[k])
                point_errors = [abs(value - expected) for _, value in estimates[k]]
                # Sum 40 identifies the two outer stations. Their chord is one unit below truth.
                observed = [expected - (sums[j] == 40) for j, (_, flag) in enumerate(valid[k]) if flag]
                assert all(abs(value - estimate) < 1e-9 for (_, value), estimate in zip(estimates[k], observed))
                errors.extend(point_errors)
            if case == 'Partitioned':
                assert all(n == 0 for _, n in field_coverage) and not errors
            if case in ('Connected', 'Loss'):
                assert field_coverage[-1][1] == 2
                assert all(abs(estimates[k][-1][1] - expected) < 1e-9
                           for k, expected in enumerate((16, 26)))
            if case == 'Loss' and i == 0:
                # The outer pair still brackets both targets but misses the bend.
                assert all(any(8 <= t <= 9 and abs(value - expected) == 1
                               for t, value in estimates[k])
                           for k, expected in enumerate((16, 26)))
            if case == 'Loss' and i in (1, 2):
                assert any(7 <= t <= 9 and n < 2 for t, n in field_coverage)
            station.append({'final_coverage': coverage[-1], 'received': s[mod, 'packets received'],
                            'final_field_coverage': field_coverage[-1][1],
                            'max_field_error': max(errors) if errors else None})
        report[case] = station
    for case in ('MultiChannel', 'WrongChannel'):
        out, s, v = run(root, args.mode, 'omnetpp.ini', case, 45)
        for i in range(2):
            assert [t for t, _ in v[f'sensor[0].app[{i}]', 'measurement']] == [0, 5, 10, 15, 20]
        rows = list(csv.DictReader((out / 'observations.csv').open()))
        for i, source, unit in [(0, 1, 3), (1, 101, 4)]:
            sent = [r for r in rows if r['kind'] == 'sent' and r['origin'] == str(source)]
            ingress = [r for r in rows if r['kind'] == f'ingress{i}']
            assert len(sent) == len(ingress) == 5
            assert [r['recordHex'] for r in sent] == [r['recordHex'] for r in ingress]
            for k, row in enumerate(sent):
                fields = struct.unpack('>BIQQHBBQd', bytes.fromhex(row['recordHex']))
                assert fields[1:4] == (source, k, k * 5_000_000_000)
                assert fields[6:8] == (unit, k)
            sink = f'shore.app[{i}]'
            assert s[sink, 'unique'] == (0 if case == 'WrongChannel' and i == 1 else 5)
            assert s[sink, 'malformed'] == (5 if case == 'WrongChannel' and i == 1 else 0)
        report[case] = {'sent_per_channel': 5, 'accepted': [s[f'shore.app[{i}]', 'unique'] for i in range(2)]}
    _, s, v = run(root, args.mode, 'omnetpp.ini', 'NetworkManagement', 45)
    client = 'shore.app[1]'
    assert values(v, client, 'responseId') == [1, 2, 3, 4]
    assert values(v, client, 'responseCode') == [69, 68, 133, 69]
    assert values(v, client, 'responseValue') == [5000, 2000, 0, 2000]
    assert s['sensor[0].app[0]', 'intervalChanges'] == 1
    assert [t for t, _ in v['sensor[0].app[0]', 'measurement']] == [0, 5, 10, 12, 14, 16, 18, 20]
    report['NetworkManagement'] = {'response_codes': [69, 68, 133, 69], 'interval_ms': [5000, 2000, 0, 2000]}
    _, _, swapped = run(root, args.mode, 'omnetpp.ini', 'MismatchedRead', 45)
    assert values(swapped, client, 'responseId') == [2, 3]
    assert values(swapped, client, 'responseCode') == [68, 133]
    report['MismatchedRead'] = {'accepted_ids': [2, 3]}
    lib = ROOT / 'src' / ('libARDORA' + ('_dbg' if args.mode == 'debug' else '') + '.so')
    report['run'] = {'mode': args.mode, 'run': 0, 'library': str(lib.resolve()), 'sha256': hashlib.sha256(lib.read_bytes()).hexdigest()}
    (root / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
