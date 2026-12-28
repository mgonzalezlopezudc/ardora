#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check R-MAC arrivals against the geometry, radio vectors and UDP deliveries."""
import argparse
from dataclasses import dataclass
from decimal import Decimal
import json
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent
CASES = ('Burst', 'QueueSplit', 'OffBand', 'NoSchedule', 'LostGrant', 'RetryLimit',
         'LostData', 'LostAck', 'Contention', 'Protected')
MS = 1_000_000  # The fixture uses nanosecond ticks.
PERIOD = 1000 * MS
CONTROL = 10 * MS
DATA = 40 * MS


@dataclass
class Transmission:
    time: int
    source: int
    kind: str
    dest: int
    burst: int
    attempt: int
    index: int
    offset: int
    duration: int
    bitmap: int


def node(mac):
    return int(mac[-2:], 16) - 1


def delay(a, b):
    # Stationary peers at 0, 150 and 75 m, propagation at 1500 m/s.
    positions = [0, 100, 50]
    return MS * abs(positions[a] - positions[b])


def vectors(path):
    ids, samples = {}, {}
    for line in path.read_text().splitlines():
        match = re.match(r'vector (\d+) OceanAccess.peer\[(\d+)\].wlan\[0\].\w+ (\w+):vector ', line)
        if match:
            number, index, name = match.groups()
            samples[int(index), name] = ids[number] = []
        elif line and line[0].isdigit():
            number, _, time, value = line.split()
            if number in ids:
                ids[number].append((int(Decimal(time) * PERIOD), int(value)))
    return samples


def check(case, folder, log):
    def require(condition, message):
        if not condition:
            raise RuntimeError(f'{case} failed, {message}')

    sca, = folder.glob('*.sca')
    vec, = folder.glob('*.vec')
    samples = vectors(vec)
    scalars = {(int(i), k): int(v) for i, k, v in re.findall(
        r'^scalar OceanAccess\.peer\[(\d+)\]\.(?:wlan\[0\]\.mac|app\[0\]) (\w+|packetReceived:count) (\d+)$',
        sca.read_text(), re.M)}
    tx = []
    learned = {}
    for line in log.splitlines():
        if line.startswith('RMAC tx '):
            _, _, tick, source, kind, dest, *fields = line.split()
            tx.append(Transmission(int(tick), node(source), kind, node(dest), *map(int, fields)))
        elif line.startswith('RMAC delay '):
            _, _, source, peer, tick = line.split()
            learned[node(source), node(peer)] = int(tick)
    expected = {(a, b): delay(a, b) for a in range(3) for b in range(3)
                if a != b and (case != 'OffBand' or 1 not in (a, b))}
    require(learned == expected, f'path delays {learned}')
    if case == 'Burst':
        # Four 500 ms slots per setup round. Check the fixed run's nonzero
        # offsets as well as the grid to catch a premature zero frame time.
        for kind, start in (('ND', 0), ('SYN', 4000 * MS)):
            frames = [f for f in tx if f.kind == kind]
            require([f.source for f in frames] == [0, 1, 2], f'{kind} sources')
            offsets = [f.time - start - f.source * 500 * MS for f in frames]
            require(any(offsets) and all(t in range(0, 4 * CONTROL, CONTROL) for t in offsets),
                    f'{kind} discovery offsets {offsets}')
        for i in range(3):
            replies = [f.time for f in tx if f.kind == 'ACK-ND' and f.source == i]
            start = (2000 + i * 500) * MS
            require(replies == [start, start + CONTROL + 1], f'peer {i} discovery replies')
    for i in range(3):
        require({1, 2, 3} <= {value for _, value in samples[i, 'radioMode']}, f'peer {i} radio modes')
        actual = samples[i, 'transmissionState']
        intervals = [(t, actual[j + 1][0]) for j, (t, value) in enumerate(actual) if value == 2]
        require(intervals == [(f.time, f.time + (DATA if f.kind == 'DATA' else CONTROL))
                              for f in tx if f.source == i], f'peer {i} physical airtimes')
        require(scalars[i, 'pending'] == 0, f'peer {i} still has a pending burst')
    queue = [v for _, v in samples[0, 'queueLength']]
    require(max(queue) == 3 and queue[-1] == 0, 'source queue')
    phase = (0, 280, 115) if case == 'Protected' else (0, 400, 245)
    for f in tx:
        if f.kind in ('ND', 'ACK-ND', 'SYN'):
            continue
        arrival = f.time + delay(f.source, f.dest)
        position = (arrival - phase[f.dest] * MS) % PERIOD
        if f.kind == 'ACK-REV':
            require(position == 0, 'ACK-REV outside R-window')
            continue
        duration = DATA if f.kind == 'DATA' else CONTROL
        for i in range(3):
            start = (f.time + delay(f.source, i) - phase[i] * MS) % PERIOD
            require(CONTROL <= start <= PERIOD - duration, f'{f} overlaps R-window at {i}')
        if f.kind == 'DATA':
            grants = [g for g in tx if g.kind == 'ACK-REV' and g.dest == f.source and g.source == f.dest
                      and (g.burst, g.attempt) == (f.burst, f.attempt)
                      and g.time + g.offset <= arrival <= g.time + g.offset + g.duration - DATA]
            require(len(grants) == 1, f'{f} outside matching grant')
        else:
            require(position + CONTROL <= 150 * MS, f'{f} outside target listen window')

    extra = int(case in ('Contention', 'Protected'))
    delivered = 0 if case in ('OffBand', 'NoSchedule', 'RetryLimit') else 3 + extra
    require(scalars[1, 'packetReceived:count'] == scalars[1, 'delivered'] == delivered, 'sink delivery')
    require(scalars[0, 'confirmed'] == delivered - extra and scalars[2, 'confirmed'] == extra, 'sender confirmation')
    data = [f for f in tx if f.kind == 'DATA']
    acks = [f.bitmap for f in tx if f.kind == 'ACK-DATA']
    revs = [f for f in tx if f.kind == 'REV']
    require(len(data) == delivered + int(case == 'LostData'), 'unexpected retransmission or missing DATA')
    if case == 'Burst':
        notices = [f for f in tx if f.kind == 'ACK-REV']
        require([f.dest for f in notices] == [2, 0] and scalars[2, 'notifications'] == 1, 'notification order')
        require(len({f.time + f.offset for f in notices}) == 1, 'inconsistent reservation start')
        require(acks == [7] and scalars[0, 'excluded'] == 1 and scalars[0, 'grants'] == 1, 'burst or window skip')
    elif case == 'QueueSplit':
        require(acks == [3, 1] and [f.burst for f in data] == [1, 1, 2], 'queue split')
    elif case in ('NoSchedule', 'OffBand'):
        require(not revs and scalars[0, 'failed'] == 3 and scalars[0, 'schedules'] == 1, 'incomplete setup')
    elif case in ('LostGrant', 'RetryLimit'):
        require(scalars[0, 'timeouts'] == scalars[0, 'busyWindows'] == scalars[1, 'emptySlots'] == 1,
                'lost grant did not leave an empty slot')
        require(all(f.attempt == 2 for f in data) and scalars[0, 'failed'] == 3 - delivered, 'grant retry')
    elif case == 'LostData':
        require(acks == [5, 1] and [f.burst for f in data] == [1, 1, 1, 2], 'selective recovery')
    elif case == 'LostAck':
        require(acks == [7, 7] and scalars[0, 'timeouts'] == scalars[1, 'repeats'] == 1, 'cached ACK')
    elif case == 'Contention':
        require(scalars[0, 'timeouts'] + scalars[2, 'timeouts'] >= 1, 'contention did not exercise backoff')
    elif case == 'Protected':
        notice = next(f for f in tx if f.kind == 'ACK-REV' and f.dest == 2)
        competing = next(f for f in revs if f.source == 2)
        require(competing.time + delay(2, 1) == notice.time + notice.offset + notice.duration + 1,
                'competing REV did not arrive one tick after the protected interval')
    return {'udp_received': delivered, 'data_frames': len(data), 'ack_bitmaps': acks,
            'reservations_requested': len(revs), 'learned_paths': len(learned),
            'mac': {f'{i}.{key}': value for (i, key), value in scalars.items()}}


def check_setup(mode, output):
    # Burst has four discovery slots, 200 ms maximum propagation and
    # 10 ms control frames. Each reply needs one extra nanosecond tick.
    for slot, valid in ((240000003, False), (240000004, True)):
        folder = output / f'setup-{slot}'
        run = subprocess.run(['ardora', '--' + mode, '-u', 'Cmdenv', '-f', 'omnetpp.ini',
                              '-c', 'Burst', '-r', '0', '--sim-time-limit=1ms',
                              f'--*.peer[*].wlan[0].mac.setupSlot={slot}ns', '--result-dir=' + str(folder)],
                             cwd=HERE, capture_output=True, text=True, timeout=90)
        log = run.stdout + run.stderr
        folder.with_suffix('.log').write_text(log)
        if valid:
            if run.returncode or 'Calling finish()' not in log:
                raise RuntimeError(f'valid R-MAC setup rejected at {slot} ns')
        elif not run.returncode or 'R-MAC setup slots must fit discovery replies and propagation' not in log:
            raise RuntimeError(f'R-MAC setup guard failed at {slot} ns')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--mode', choices=('release', 'debug'), required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    check_setup(args.mode, output)
    cases = {}
    for case in CASES:
        folder = output / case
        run = subprocess.run(['ardora', '--' + args.mode, '-u', 'Cmdenv', '-f', 'omnetpp.ini',
                              '-c', case, '-r', '0', '--result-dir=' + str(folder)],
                             cwd=HERE, capture_output=True, text=True, timeout=90)
        log = run.stdout + run.stderr
        (output / (case + '.log')).write_text(log)
        if run.returncode or 'Simulation time limit reached' not in log or 'Calling finish()' not in log:
            raise RuntimeError(f'{case} failed, see {output / (case + ".log")}')
        cases[case] = check(case, folder, log)
    results = {'mode': args.mode, 'simulations_run': len(cases), 'cases': cases}
    (output / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
    print(f'{len(cases)} R-MAC scenarios passed in {args.mode} mode')


if __name__ == '__main__':
    main()
