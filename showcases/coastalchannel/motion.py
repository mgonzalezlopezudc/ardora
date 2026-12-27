# SPDX-License-Identifier: LGPL-3.0-or-later
"""Apply a controlled velocity perturbation to an existing measured replay."""
import csv
import importlib.util
import math
from pathlib import Path
import shutil
import sys

HERE = Path(__file__).resolve().parent
PHYSICS = HERE.parent / 'oceanphysics'
spec = importlib.util.spec_from_file_location('measured_control', PHYSICS / 'check.py')
replay = importlib.util.module_from_spec(spec)
spec.loader.exec_module(replay)
require = replay.require


def perturb(trace):
    # The Red 2 file already contains the residual measured phase and tap
    # powers. Superimpose offsets only. A lost pilot has no phase slope.
    labels = []
    with trace.open('w') as stream:
        for i, (n, phase, taps) in enumerate(replay.frames(PHYSICS / 'red_2.trace')):
            stage = i % 10
            current = -.6 if stage < 3 else .6
            previous = -.6 if stage <= 3 else .6
            label = 'approach' if stage < 3 else 'recede'
            if stage == 3:
                label = 'reverse'
            elif stage == 6:
                label = 'lost-pilot'
            elif stage == 7:
                label = 'reacquired'
            labels.append(label)
            k = -math.tau * 25000 / 1500 / 19200
            modified = []
            for j, value in enumerate(phase):
                if j < n:
                    modified.append(phase[n] if stage == 6 else value + k * previous * (j - n))
                else:
                    modified.append(value + k * current * (j - n))
            print(n, len(taps), *modified, *(v for tap in taps for v in tap), file=stream)
    return labels


def verify(mode, out, run):
    control = out / 'frame-grid'
    run([sys.executable, PHYSICS / 'check.py', '--mode', mode, '--output', control], out / 'frame-grid.log')
    trace = out / 'motion.trace'
    labels = perturb(trace)
    frames = replay.frames(trace)
    results = {}
    for case in ('Red', 'RedCompensated', 'Sensitivity'):
        d = out / case
        d.mkdir()
        for filename in ['waveform-profile.txt', 'waveform-per.csv']:
            shutil.copyfile(control / 'Red' / filename, d / filename)
        vec, sca = d / 'run.vec', d / 'run.sca'
        config = 'Red' if case == 'Sensitivity' else case
        args = [HERE.parents[1] / 'bin/ardora', '--' + mode, '-u', 'Cmdenv', '-f', PHYSICS / 'omnetpp.ini',
                '-c', config, f'--result-dir={d}', f'--output-vector-file={vec}', f'--output-scalar-file={sca}',
                f'--*.radioMedium.propagation.replayFile="{trace}"', '--*.radioMedium.recordTransmissionLog=true',
                '--*.radioMedium.recordReceptionLog=true']
        if case == 'Sensitivity':
            args.extend(['--**.receiver.analogModel.defaultSensitivity=-10dBm', '--sim-time-limit=1.15s',
                         '--cmdenv-express-mode=false', '--*.receiver.cmdenv-log-level=info'])
        run(args, d / 'run.log')
        events = [line.split() for line in (d / f'{config}-0.tlog').read_text().splitlines()]
        tx = {int(r[5]): r for r in events if r[0] == 'T'}
        rx = {int(r[5]): r for r in events if r[0] == 'R'}
        if case == 'Sensitivity':
            log = (d / 'run.log').read_text()
            require(set(tx) == {0, 1} and not rx and replay.scalar(sca, 'PER attempts') == 0 and
                    'Reception started: not attempting' in log and 'transmissionId = 0,' in log and
                    'transmissionId = 1,' not in log and
                    'scalar MeasuredReplay.sink packets:count 0' in sca.read_text(), 'Sensitivity or cutoff')
            results[case] = dict(ineligible=1, in_flight=1, valid_bytes=0)
            continue
        require(set(tx) == set(rx) == set(range(100)) and len(events) == 200 and
                replay.scalar(sca, 'PER attempts') == 100, 'Incomplete attempt inventory')
        snir = replay.vector(vec, 'MeasuredReplay.measurement', 'meanSnir:vector')
        decoded = replay.vector(vec, 'MeasuredReplay.measurement', 'decoded:vector')
        sizes = replay.vector(vec, 'MeasuredReplay.sink', 'packetLengths:vector')
        end = replay.vector_times(vec, 'MeasuredReplay.measurement', 'decoded:vector')
        require(len(snir) == len(decoded) == len(end) == 100 and sizes == [40] * 100 and
                replay.vector_times(vec, 'MeasuredReplay.sink', 'packetLengths:vector') == end and
                replay.vector_times(vec, 'MeasuredReplay.measurement', 'meanSnir:vector') == end,
                'Decision and sink records must refer to the same arrival')
        tracking = config == 'RedCompensated'
        with (d / 'attempts.csv').open('w') as f:
            writer = csv.writer(f)
            writer.writerow(('attempt', 'receiver', 'motion', 'departure_s', 'arrival_s', 'end_s',
                             'retention', 'mean_snir', 'decoded', 'valid_bytes'))
            for i, frame in enumerate(frames):
                expected_end = 1110000000 + i * 100000000 + round(frame[2][-1][0] * 1e9)
                require(tx[i][4] == rx[i][4] == f'generator-{i}' and rx[i][1] == 'MeasuredReplay.receiver' and
                        round(float(tx[i][7]) * 1e9) == 1000000000 + i * 100000000 and
                        round(float(rx[i][7]) * 1e9) == 1100000000 + i * 100000000 and
                        round(float(rx[i][14]) * 1e9) == end[i] == expected_end, f'Arrival {i}')
                require(math.isclose(snir[i], replay.predicted(frame, 25000, tracking), rel_tol=3e-6) and
                        decoded[i] in (0, 1), f'Integrated power or outcome {i}')
                valid = int(sizes[i] / 8) if decoded[i] else 0
                writer.writerow((i, rx[i][1], labels[i], tx[i][7], rx[i][7], rx[i][14],
                                 replay.retention(*frame[:2], tracking), snir[i], int(decoded[i]), valid))
        failures = int(replay.scalar(sca, 'PER failures'))
        require(0 < failures < 100 and failures == 100 - sum(decoded), 'Failed decoding counted as valid')
        results[case] = dict(attempts=100, failures=failures, valid_bytes=int(sum(decoded) * 5),
                             outside_table=int(replay.scalar(sca, 'PER outside table range')))
    for name in ('Red', 'RedCompensated'):
        with (out / name / 'attempts.csv').open() as f:
            power = [float(r['retention']) for r in csv.DictReader(f)]
        if name == 'Red':
            raw = power
        else:
            for i in range(0, 100, 10):
                require(power[i] > raw[i] and power[i + 3] < raw[i + 3] and power[i + 6] == raw[i + 6]
                        and power[i + 7] > raw[i + 7], 'Phase prediction or tracking loss')
    return results
