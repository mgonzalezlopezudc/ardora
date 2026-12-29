# SPDX-License-Identifier: LGPL-3.0-or-later
"""Alternate the two builds on flagged workloads, reversing the order every pair."""
import argparse
import importlib.util
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def runner(root, reference):
    path = root / 'tests/maritime/fleet_load.py'
    spec = importlib.util.spec_from_file_location('fleet_load', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    for name, digest in reference['workload']['inputs'].items():
        module.require(module.digest(root / name) == digest, f'Changed input {name}')
    return module


def repeat(before, after, out):
    out.mkdir(parents=True)
    reference = json.loads((HERE / 'integrated.json').read_text())
    cases = sorted({row['case'] for row in reference['alerts']})
    builds = {name: runner(root, reference) for name, root in [('baseline', before), ('integrated', after)]}
    result = {name: dict(library=module.digest(module.ROOT / 'src/libARDORA.so'),
                         samples={case: [] for case in cases}) for name, module in builds.items()}
    for n in range(7):
        for case in cases:
            config = tuple(map(int, case.split('-')))
            for name in (list(builds) if n % 2 else reversed(builds)):
                row = builds[name].run_one(out / f'{case}-{name}-{n}', config, 'release')
                for metric in ('events', 'stored_per_sender_B'):
                    if row[metric] != reference['summary'][case][metric]:
                        raise ValueError(f'Changed {metric}')
                if n:
                    result[name]['samples'][case].append(row)
    for name, record in result.items():
        record['summary'] = {case: builds[name].summarize(rows) for case, rows in record['samples'].items()}
    (out / 'alternating.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('integrated', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    repeat(args.baseline.resolve(), args.integrated.resolve(), args.output.resolve())
