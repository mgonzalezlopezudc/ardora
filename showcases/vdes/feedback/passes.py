# SPDX-License-Identifier: LGPL-3.0-or-later
"""Generate and execute matched circular passes and the overlap control."""
import argparse
from dataclasses import dataclass
from math import degrees, sqrt
from pathlib import Path
import os
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(HERE.parent / 'constellation'))
from generate_leo_pass import MU_KM3_S2, OMEGA_EARTH, RE_KM, sat_ecef_m

# Altitude in km, N/S peak latitude in degrees and second pass offset in seconds.
TRACKS = {1: (1250, 6.5, 0), 2: (1250, 6.5, 18), 3: (1250, 6.5, 180),
          4: (1350, 7.0, 0), 5: (1350, 7.0, 18), 6: (1350, 7.0, 180)}
STEP = 5


@dataclass(frozen=True)
class Case:
    track: int
    arm: int
    access: int = 811
    extra: int = 2
    threshold: int = 2

    @property
    def offset(self):
        return TRACKS[self.track][2] if self.track else 0


def campaign():
    control = [Case(0, arm, extra=0) for arm in range(8)]
    diagnostic = [Case(track, 1, threshold=6) for track in TRACKS]
    sweep = [Case(track, arm, seed) for track in TRACKS for seed in (811, 816, 817, 822)
             for arm in (0, 1, 2, 3, 6, 7)]
    return control + diagnostic + sweep


def position(track, station, second):
    if not track:
        return 7353137, 0, (1 - 2 * station) * (740000 - 300 * second)
    altitude, latitude, lag = TRACKS[track]
    peak = 180 + station * lag
    # At peak the argument of latitude is +/-90 degrees and ECEF longitude is zero.
    sign = 1 - 2 * station
    rate = sqrt(MU_KM3_S2 / (RE_KM + altitude)**3)
    return sat_ecef_m(second, altitude, latitude, degrees(OMEGA_EARTH * peak) - sign * 90,
                      sign * 90 - degrees(rate * peak))


def paths(tracks):
    yield '<passes>'
    for track in sorted(tracks):
        for station, prefix in enumerate('ab'):
            yield f'<path id="{prefix}{track}">'
            for t in range(0, 481, STEP if track else 480):
                x, y, z = position(track, station, t)
                yield f'<sample time="{t}" x="{x:.8f}" y="{y:.8f}" z="{z:.8f}"/>'
            yield '</path>'
    yield '</passes>'


def fixture(cases):
    text = (HERE / 'Pass.test.in').read_text()
    for name in ('track', 'access', 'arm', 'extra', 'offset', 'threshold'):
        suffix = 'dB' if name == 'threshold' else ''
        items = ','.join(str(getattr(c, name)) + suffix for c in cases)
        sweep = '${' + name + '=' + items + ('}' if name == 'track' else ' ! track}')
        text = text.replace('@' + name.upper() + '@', sweep)
    return (text.replace('@COUNT@', str(len(cases))).replace('@MAX@', str(len(cases) - 1))
            .replace('@PATHS@', '\n'.join(paths({c.track for c in cases}))))


def run(cases, mode, output):
    output.mkdir(parents=True)
    with tempfile.NamedTemporaryFile('w', suffix='.test', prefix='Pass', dir=HERE) as test:
        test.write(fixture(cases))
        test.flush()
        env = dict(os.environ, MODE=mode, PASS_LOG=str(output / 'native.log'))
        subprocess.run(['tests/run-test', test.name], cwd=ROOT, env=env, check=True)
    with (output / 'native.log').open() as source, (output / 'trace.events').open('w') as stream:
        stream.writelines(row for row in source if row.startswith('Feedback '))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--mode', choices=['release', 'debug'], default='release')
    args = parser.parse_args()
    run(campaign(), args.mode, args.output.resolve())
