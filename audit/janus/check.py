"""Verify the pinned review inventory and compare a rerun, excluding CPU time."""
import csv
from pathlib import Path
import re
import subprocess
import sys

from study import COUNT, HERE, ROOT, cases


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def check_review():
    fixtures = read(HERE / 'fixtures.csv')
    paths = subprocess.check_output(['git', 'ls-tree', '-r', '--name-only', 'ea273063', 'tests'],
                                    cwd=ROOT, text=True).splitlines()
    selected = {p for p in paths if re.search(r'/[^/]*Janus[^/]*\.test$', p) or
                (p.startswith('tests/protocol/janus/') and p.endswith('.test'))}
    assert len(fixtures) == len(selected) == 29
    assert {f['Repository path'] for f in fixtures} == selected
    assert len({f['Finding'] for f in fixtures}) == 29
    groups = {}
    for fixture in fixtures:
        for group in fixture['Groups in debug and release'].split(' / '):
            name = group.split()[0]
            assert name not in groups
            groups[name] = group
    assert len(groups) == 71
    for group in groups.values():
        assert set(re.findall(r'\+(\w+)', group)) <= groups.keys()
    requirements = read(HERE / 'requirements.csv')
    assert len(requirements) == len({row['ID'] for row in requirements}) == 21
    assert {(gid, key) for gid, group in groups.items() for key in re.findall(r'\bJ\d+[ab]?\b', group)} == {
        (gid, row['ID']) for row in requirements for gid in row['Groups'].split()}
    for mode in ['Debug', 'Release']:
        for status, n in [('Covered', 9), ('Partially covered', 11), ('Outside the selected profile', 1)]:
            assert sum(r[mode] == status for r in requirements) == n


def check_results(path):
    saved = read(HERE / 'results.csv')
    actual = read(path)
    assert len(actual) == len(saved) == 468
    grid = {(mode, seed, *case) for mode in ('threshold', 'chip', 'per')
            for seed in (range(42, 46) if mode == 'per' else [42]) for case in cases(mode)}
    for row, expected in zip(actual, saved, strict=True):
        assert float(row.pop('cpu_us_per_offer')) > 0
        expected.pop('cpu_us_per_offer')
        assert row == expected, (row, expected)
        grid.remove((row['mode'], *(float(row[key]) for key in
                     ['seed', 'noise_delta_db', 'jammer_uW', 'offset_chips', 'tone', 'pulses', 'cargo'])))
        offers, attempts, phy, exact = (int(row[k]) for k in ['offers', 'attempts', 'phy_ok', 'exact_frames'])
        assert 0 <= exact <= phy <= attempts <= offers == COUNT
        if row['mode'] == 'chip':
            assert int(row['intact_preamble']) == phy
        else:
            assert not row['intact_preamble']
        cargo = int(row['cargo'])
        assert row['latency_s'] == (('1.7' if cargo else '1.2') if exact else '')
        assert float(row['frame_bps']) == round(exact * (96 if cargo else 64) / (3 * offers), 4)
    assert not grid


if __name__ == '__main__':
    if not __debug__:
        sys.exit('Run with assertions enabled')
    check_review()
    check_results(Path(sys.argv[1]))
    print('Verified 29 fixtures, 71 groups, 21 requirements and 468 run records.')
