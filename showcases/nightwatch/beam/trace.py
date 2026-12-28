#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run both optical cases and extract application packet observations."""

import argparse
from decimal import Decimal
import json
import math
from pathlib import Path
import shlex
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
EXPECTED = {
    "Narrow": (8, {4, 5, 14, 15, 16, 17, 18, 19}),
    "Wide": (25, {1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 13, 14, 15, 16}),
}
SOURCE = "OpticalSurvey.surveyor.app[0]"
SINK = "OpticalSurvey.logger.app[0]"
SENT = (SOURCE, "packetSent:vector(packetBytes)")
RECEIVED = (SINK, "packetReceived:vector(packetBytes)")
SEQUENCE = (SINK, "rcvdPkSeqNo:vector")


def load_vectors(path):
    wanted = {SENT, RECEIVED, SEQUENCE}
    ids, values = {}, {key: {} for key in wanted}
    for line in path.read_text().splitlines():
        if line.startswith("vector "):
            _, vector_id, module, name, columns = shlex.split(line)
            key = (module, name)
            if key in wanted:
                if columns != "ETV" or key in ids.values():
                    raise ValueError(f"Invalid or duplicate vector: {key}")
                ids[vector_id] = key
        elif line and line[0].isdigit():
            vector_id, *columns = line.split()
            if vector_id in ids:
                event, tick, value = columns
                sample = (int(event), Decimal(tick))
                if sample in values[ids[vector_id]]:
                    raise ValueError("Duplicate vector sample")
                values[ids[vector_id]][sample] = Decimal(value)
    if set(ids.values()) != wanted:
        raise ValueError("Missing application vectors")
    return values


def load_run_metadata(path, case):
    attrs, config, params = {}, {}, {}
    for line in path.read_text().splitlines():
        if line.startswith(('attr ', 'config ', 'par ')):
            parts = shlex.split(line)
            if parts[0] == 'par':
                _, module, name, value = parts
                key = (module, name)
                if key in params:
                    raise ValueError(f"{case}: duplicate effective parameter {key}")
                params[key] = value
            elif parts[0] == 'config':
                _, key, value = parts
                config[key] = value
            # Only run attributes precede the first config or component record.
            elif not config and len(parts) == 3:
                attrs[parts[1]] = parts[2]
    expected_attrs = {'configname': case, 'network': 'ardora.examples.underwateroptical.OpticalSurvey',
                      'runnumber': '0', 'repetition': '0', 'seedset': '0'}
    if any(attrs.get(key) != value for key, value in expected_attrs.items()):
        raise ValueError(f"{case}: unexpected run identity {attrs}")
    if config.get('sim-time-limit') != '21s' or config.get('warmup-period') != '0s':
        raise ValueError(f"{case}: unexpected simulation horizon or warmup")
    return params


def require_param(params, module, name, value):
    actual = params.get((module, name))
    if actual != value:
        raise ValueError(f"{module}.{name}: expected {value}, got {actual}")


def quantity(params, module, name, unit):
    value = params.get((module, name), '')
    if not value.endswith(unit):
        raise ValueError(f"{module}.{name}: expected unit {unit}, got {value}")
    number = float(value[:-len(unit)])
    if not math.isfinite(number):
        raise ValueError(f"{module}.{name}: non-finite value")
    return number


def geometry(params, case):
    loss = 'OpticalSurvey.radioMedium.pathLoss'
    source = 'OpticalSurvey.surveyor.mobility'
    sink = 'OpticalSurvey.logger.mobility'
    for module, name, value in [
        (source, 'typename', '"ardora.mobility.single.MarineTraceMobility"'),
        (source, 'traceFile', '"track.trace"'), (source, 'nodeId', '0'),
        (source, 'is3D', 'true'), (source, 'faceForward', 'false'),
        (sink, 'typename', '"inet.mobility.static.StationaryMobility"'),
        (sink, 'initFromDisplayString', 'false'),
        (loss, 'typename', '"ardora.physicallayer.wireless.optical.OpticalPathLoss"'),
    ]:
        require_param(params, module, name, value)
    expected_angle = EXPECTED[case][0]
    angle = math.degrees(quantity(params, loss, 'beamHalfAngle', 'rad'))
    if not math.isclose(angle, expected_angle, abs_tol=1e-10):
        raise ValueError(f"{case}: unexpected beam angle {angle}")
    x = quantity(params, sink, 'initialX', 'm')
    y = quantity(params, sink, 'initialY', 'm')
    z = quantity(params, sink, 'initialZ', 'm')
    heading = quantity(params, sink, 'initialHeading', 'deg')
    elevation = quantity(params, sink, 'initialElevation', 'deg')
    bank = quantity(params, sink, 'initialBank', 'deg')
    if (x, y, z, heading, elevation, bank) != (0, 0, -30, 180, 0, 0):
        raise ValueError(f"{case}: unexpected receiver pose")
    return round(angle, 10), dict(x_m=x, z_m=z)


def track_points():
    numbers = [float(n) for n in (HERE / "track.trace").read_text().split()]
    if len(numbers) % 4:
        raise ValueError("Invalid 3D track")
    points = [dict(time_s=numbers[i], x_m=numbers[i+1], z_m=numbers[i+3])
              for i in range(0, len(numbers), 4)]
    if any(numbers[i+2] != 0 for i in range(0, len(numbers), 4)):
        raise ValueError("Replay assumes motion in the x-z plane")
    if any(a['time_s'] >= b['time_s'] for a, b in zip(points, points[1:])):
        raise ValueError("Track times must increase")
    return points


def position(points, time):
    for a, b in zip(points, points[1:]):
        if a['time_s'] <= time <= b['time_s']:
            f = (time - a['time_s']) / (b['time_s'] - a['time_s'])
            return {k: round(a[k] + f * (b[k] - a[k]), 6) for k in ('x_m', 'z_m')}
    raise ValueError(f"Time {time} is outside track")


def run_case(case, output, points):
    command = ["ardora", "--release", "-u", "Cmdenv", "-c", case, "-r", "0", f"--result-dir={output}"]
    result = subprocess.run(command, cwd=HERE, capture_output=True, text=True)
    if result.returncode or "Simulation time limit reached -- at t=21s" not in result.stdout:
        raise RuntimeError(f"{case} failed or did not reach its horizon:\n{result.stdout}\n{result.stderr}")
    vecs = list(output.glob("*.vec"))
    if len(vecs) != 1:
        raise ValueError(f"{case}: expected one vector file")
    scalars = list(output.glob("*.sca"))
    if len(scalars) != 1:
        raise ValueError(f"{case}: expected one scalar file")
    params = load_run_metadata(scalars[0], case)
    angle, receiver = geometry(params, case)
    series = load_vectors(vecs[0])
    sends = sorted(series[SENT].items())
    if len(sends) != 21 or any(value != 16 or tick != Decimal('0.5') + i
                                for i, ((_, tick), value) in enumerate(sends)):
        raise ValueError(f"{case}: unexpected offered workload")
    if series[RECEIVED].keys() != series[SEQUENCE].keys():
        raise ValueError(f"{case}: sink byte and sequence vectors do not match")
    receipts = {}
    for event, sequence in series[SEQUENCE].items():
        if sequence != int(sequence) or series[RECEIVED][event] != 16:
            raise ValueError(f"{case}: invalid sink sample")
        seq = int(sequence)
        if seq in receipts or not 0 <= seq < len(sends) or event[1] < sends[seq][0][1]:
            raise ValueError(f"{case}: invalid or duplicate packet sequence {seq}")
        receipts[seq] = event[1]
    _, expected = EXPECTED[case]
    if receipts.keys() != expected:
        raise ValueError(f"{case}: observed sequences {sorted(receipts)}, expected {sorted(expected)}")
    packets = []
    for seq, ((_, tick), _) in enumerate(sends):
        t = float(tick)
        packets.append(dict(sequence=seq, send_time_s=t,
                            receive_time_s=float(receipts[seq]) if seq in receipts else None,
                            **position(points, t)))
    return dict(id=case, beam_half_angle_deg=angle, sent=len(sends), received=len(receipts), packets=packets), params, receiver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='compare fresh runs with trace.json')
    args = parser.parse_args()
    points = track_points()
    with tempfile.TemporaryDirectory(prefix='ardora-light-curtain-') as tmp:
        runs, parameters, receivers = [], [], []
        for case in EXPECTED:
            output = Path(tmp) / case
            output.mkdir()
            run, params, receiver = run_case(case, output, points)
            runs.append(run)
            parameters.append(params)
            receivers.append(receiver)
    # The effective module parameters must differ in exactly the selected factor.
    angle_key = ('OpticalSurvey.radioMedium.pathLoss', 'beamHalfAngle')
    differences = {key for key in parameters[0].keys() | parameters[1].keys()
                   if parameters[0].get(key) != parameters[1].get(key)}
    if differences != {angle_key} or receivers[0] != receivers[1]:
        raise ValueError(f'Effective parameters do not form a matched pair: {differences}')
    if [p['send_time_s'] for p in runs[0]['packets']] != [p['send_time_s'] for p in runs[1]['packets']]:
        raise ValueError('Cases do not have matched workloads')
    data = dict(duration_s=21, transmitter_track=points, receiver=receivers[0], runs=runs)
    path = HERE / 'trace.json'
    if args.check:
        if not path.exists() or json.loads(path.read_text()) != data:
            raise ValueError('trace.json does not match the fresh simulation results')
        print('trace.json matches fresh Narrow and Wide runs (8 and 14 of 21 received).')
    else:
        path.write_text(json.dumps(data, indent=2) + '\n')
        print(f'Wrote {path} (8 and 14 of 21 received).')


if __name__ == '__main__':
    main()
