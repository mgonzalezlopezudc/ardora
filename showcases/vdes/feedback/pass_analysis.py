# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reconstruct asynchronous satellite arrivals and score per-vessel outcomes."""
from collections import defaultdict
import argparse
import gzip
from math import asin, cos, degrees, dist, isclose, pi, radians, sin, sqrt
from pathlib import Path
from statistics import fmean
from tempfile import TemporaryDirectory

from analyze import read, require, write_trials
from overlap import ARMS, C
from passes import ROOT, STEP, TRACKS, campaign, position
from generate_leo_pass import elevation_deg

REFERENCE = ROOT / 'audit/coexistence/overlap/trace.events.gz'


def orbit(track, station, t):
    """Circular motion in the basis at maximum latitude, followed by Earth rotation."""
    if track == 0:
        return (7353137, 0, (1 - 2 * station) * (740000 - 300 * t))
    altitude, inc, lag = TRACKS[track]
    radius = (6371 + altitude) * 1000
    elapsed = t - 180 - station * lag
    angle = sqrt(3.986004418e14 / radius ** 3) * elapsed
    theta = 7.2921159e-5 * elapsed
    x = radius * cos(radians(inc)) * cos(angle)
    y = radius * sin(angle)
    z = radius * sin(radians(inc)) * cos(angle)
    return (x * cos(theta) + y * sin(theta), y * cos(theta) - x * sin(theta), z if not station else -z)


def geometry():
    """Check rise and set at the equatorial reference, beyond the traffic window."""
    rows = []
    for track, (height, latitude, lag) in TRACKS.items():
        for station in (0, 1):
            peak = 180 + station * lag
            crossings = []
            for direction in (-1, 1):
                inside, outside = peak, peak + direction * 1200
                for _ in range(50):
                    mid = (inside + outside) / 2
                    if orbit(track, station, mid)[0] > 6378137:
                        inside = mid
                    else:
                        outside = mid
                for sign in (-1, 1):
                    xyz = position(track, station, mid + sign * direction * .001)
                    require(sign * elevation_deg((6378137, 0, 0), xyz) < 0, 'Wrong horizon crossing')
                crossings.append(round(mid, 6))
            rows.append(dict(track=track, station=station, altitude_km=height,
                             peak_lat_deg=latitude * (1 - 2 * station), peak_s=peak,
                             rise_s=crossings[0], set_s=crossings[1]))
    return rows


def interpolated(track, station, time):
    a = time - time % STEP
    return tuple(x + (y - x) * ((time - a) / STEP)
                 for x, y in zip(orbit(track, station, a), orbit(track, station, a + STEP)))


def transmissions(case, trial):
    stations = 1 if case.arm == 0 else 2
    expected_w = 1.5625 if case.arm in (3, 6, 7) else 3.125
    positions = {}
    for t, station, x, y, z in trial['position']:
        key = float(t), int(station)
        xyz = interpolated(case.track, key[1], key[0])
        require(key not in positions and 0 <= key[1] < stations and
                dist(xyz, (float(x), float(y), float(z))) < 7, 'Wrong station or position')
        positions[key] = xyz
    paths = defaultdict(set)
    slots = {}
    exposures = defaultdict(list)
    elevations = []
    for row in trial['air'] + trial['exposure']:
        t, i, k = float(row[0]), int(row[1]), int(row[2])
        key = t, i
        require(key in positions and k not in paths[key], 'Duplicate or unknown path')
        paths[key].add(k)
        xyz = positions[key]
        y = (1010 + 4 * t, 20600 + 7 * t, 41000 + 4 * t, 61300 + 4 * t)[k]
        distance = dist(xyz, (6378137, y, 0))
        elevations.append(degrees(asin((xyz[0] - 6378137) / distance)))
        if case.track:
            require(distance >= 1450000 and elevations[-1] >= 48, 'Outside orbital footprint')
        if k < 2:
            mode = int(row[3])
            start, end, watts, received = map(float, row[5:])
            require(mode in (25, 28) and watts == expected_w and abs(float(row[4]) - xyz[2]) < 1,
                    'Unexpected mode, power or altitude')
            require((case.arm != 2 or mode == 25) and (case.arm not in (0, 1, 3) or mode == 28),
                    'Wrong fixed policy band')
            require(slots.setdefault(key, mode) == mode, 'Inconsistent bands')
            freq = 161837500 if mode == 28 else 161912500
            gain = 1.5 * (1 - ((xyz[0] - 6378137) / distance)**2)
            predicted = expected_w * gain * (C / (4 * pi * freq * distance))**2
            require(isclose(received, predicted, rel_tol=1e-5), 'Unexpected RF power')
        else:
            start, end = map(float, row[3:])
            mode = slots[key]
        duration = 86112 / 36000 if mode == 28 else 10046 / 4200
        require(abs(start - t - distance / C) < 3e-12 and abs(end - start - duration) < 3e-12,
                'Wrong propagation or burst time')
        if mode == 28:
            exposures[k].append((start, end, i))
    require(paths.keys() == positions.keys() and all(v == set(range(2 + case.extra)) for v in paths.values()),
            'Missing receiver path')
    joules = sum(expected_w * (86112 / 36000 if m == 28 else 10046 / 4200) for m in slots.values())
    return exposures, slots, joules, min(elevations, default=None)


def terrestrial(case, trial, exposures):
    sent = {}
    exposed = set()
    for row in trial['tx'] + trial['offer']:
        t, k, j, start, end = float(row[0]), int(row[1]), int(row[2]), float(row[3]), float(row[4])
        distance = (1000, 600 + 3 * t, 1000, 1300)[k]
        require((k, j) not in sent and abs(start - t - distance / C) < 3e-12 and
                abs(end - start - 1984 / 76800) < 3e-12, 'Invalid offer or propagation')
        sent[k, j] = end
        if any(a < end and start < b for a, b, _ in exposures[k]):
            exposed.add((k, j))
    received = {(int(k), int(j)): float(t) for _, k, j, t in trial['rx']}
    expected = {(k, j) for k in range(2 + case.extra) for j in range(1, 25)}
    require(set(sent) == expected and len(received) == len(trial['rx']) and
            all(sent.get(key) == t for key, t in received.items()), 'Offer/receipt mismatch')
    missing = expected - received.keys()
    losses = [sum(k == i for k, _ in missing) for i in range(2 + case.extra)]
    # Retain losses without a data overlap instead of assigning them to a satellite.
    return losses, len(exposed), len(missing - exposed)


def score(n, case, trial):
    require(trial['pass'] == [('0', str(case.offset), str(case.extra), str(case.track))] and
            trial['arm'] == [('0', str(case.arm))] and trial['start'][0][1] == str(case.access),
            'Wrong track, offset, arm or seed')
    exposures, slots, joules, elevation = transmissions(case, trial)
    losses, exposed, outside = terrestrial(case, trial, exposures)
    receipts = [24 - v for v in losses]
    delays = {}
    successes = set()
    stations = 1 if case.arm == 0 else 2
    for check, i, j, success, result in trial['outcome']:
        pair = int(i), int(j)
        start = 40 + 60 * pair[1] + case.offset * pair[0]
        require(pair not in delays and success in ('0', '1') and
                start < float(result) <= float(check) == start + 60, 'Wrong completion or duplicate')
        delays[pair] = float(result) - start if success == '1' else 60
        if success == '1':
            successes.add(pair)
    require(set(delays) == {(i, j) for i in range(stations) for j in range(1, 4)} and
            trial['end'] == [('480', str(stations))], 'Incomplete cycle')
    delivered = {(int(i), int(j)) for _, i, j in trial['delivery']}
    require(successes <= delivered <= delays.keys() and len(delivered) == len(trial['delivery']),
            'Invalid delivery or confirmation')
    # Each station has three disjoint 60 s requests, including all retries.
    attempted = {(i, int((t - 40 - i * case.offset) // 60)) for t, i in slots}
    require(delivered <= attempted <= delays.keys(), 'Burst outside a request or receipt without a burst')
    simultaneous = sum(a < d and c < b for a, b, i in exposures[0] if i == 0
                       for c, d, j in exposures[0] if j == 1)
    if case.offset == 180:
        require(simultaneous == 0, 'Separated passes have overlapping data')
    return dict(trial=n, track=case.track, offset_s=case.offset, seed=case.access, threshold_db=case.threshold,
                arm=ARMS[case.arm], burst_count=len(slots), no_burst=len(delays) - len(attempted), coincident_pairs=simultaneous,
                min_elevation_deg='' if elevation is None else round(elevation, 4),
                offered=sum(receipts) + sum(losses), exposed=exposed, lost=sum(losses), outside=outside,
                **{f'lost_{k}': losses[k] if k < len(losses) else '' for k in range(4)},
                worst=max(losses), jain=round(sum(receipts)**2 / (len(receipts) * sum(v*v for v in receipts)), 7)
                if any(receipts) else '', requests=len(delays), delivered=len(delivered), confirmed=len(successes),
                charged_s=round(fmean(delays.values()), 6), data_rf_j=round(joules, 6))


def summarize(rows):
    return dict(passes=len(rows), **{k: sum(row[k] for row in rows) for k in
                ('offered', 'lost', 'outside', 'requests', 'no_burst', 'delivered', 'confirmed', 'coincident_pairs')},
                worst_vessel_lost=max(sum(row[f'lost_{k}'] for row in rows) for k in range(4)),
                charged_s=round(fmean(row['charged_s'] for row in rows), 6),
                data_rf_j=round(fmean(row['data_rf_j'] for row in rows), 6))


def select(rows):
    choices = []
    for offset in (0, 18, 180):
        subset = [r for r in rows if r['track'] and r['offset_s'] == offset and r['threshold_db'] == 2]
        arms = [ARMS[i] for i in (0, 1, 2, 3, 6, 7)]
        def fold(arm, test):
            sample = [r for r in subset if r['arm'] == arm and (r['track'] > 3) == test and (r['seed'] >= 817) == test]
            require(len(sample) == 2, 'Incomplete policy split')
            return summarize(sample)
        def rank(arm):
            fit = fold(arm, False)
            return (-fit['confirmed'], fit['worst_vessel_lost'], fit['lost'], fit['charged_s'], fit['data_rf_j'], arm)
        winner = min(arms[1:], key=rank)
        for arm in arms:
            choices.append(dict(offset_s=offset, arm=arm, selected=int(arm == winner), **fold(arm, True)))
    return choices


def analyze(trace, output):
    cases = campaign()
    trials = read(trace, len(cases))
    with TemporaryDirectory() as work:
        ref = Path(work) / 'trace'
        ref.write_bytes(gzip.decompress(REFERENCE.read_bytes()))
        old = read(ref, 288)
    rows = []
    baselines = {}
    for n, case in enumerate(cases):
        t = trials[n]
        if not case.track:
            for field in ('air', 'tx', 'decision', 'outcome'):
                require(t[field] == old[n][field], f'Changed control {field} in {n}')
            require([v[1:] for v in t['rx']] == [v[1:] for v in old[n]['rx']], 'Changed control receipts')
        sent = sorted(r[:5] for r in t['tx'] + t['offer'])
        require(baselines.setdefault((case.extra, case.access), sent) == sent, f'{n}: traffic changed')
        try:
            rows.append(score(n, case, t))
        except ValueError as exc:
            raise ValueError(f'Pass {n}: {exc}') from exc
    write_trials(geometry(), output / 'geometry.csv')
    write_trials(rows, output / 'passes.csv')
    write_trials(select(rows), output / 'heldout.csv')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('trace', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    analyze(args.trace, args.output)
