#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Re-run the paired showcase and extract measured events, using only Python's stdlib."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

HERE = Path(__file__).resolve().parent
PREFIX = 'VdesConstellationDtn.'
METRICS = {
    'generated': ('source.app[0]', 'generated'),
    'sat_submitted': ('gateway.app[0]', 'satSubmitted'),
    'sat_success': ('gateway.app[0]', 'satSuccess'),
    'sat_failure': ('gateway.app[0]', 'satFailure'),
    'sat_interrupted': ('gateway.app[0]', 'satResult-4'),
    'satellite_receipts': ('sat[0].satApp', 'satReceipts'),
    'relay_accepted': ('groundRelay.agent', 'accepted'),
    'relay_udp_submitted': ('groundRelay.agent', 'udpSubmitted'),
    'shore_unique': ('shore.app[1]', 'unique'),
}
EVENTS = {
    'generated': ('send observation', 'source.app[0]'),
    'submitted': ('observation service', 'gateway.app[0]'),
    'access_start': ('VDE-SAT RAC', 'ship[0].satRadio.transmitter'),
    'access_arrival': ('VDE-SAT RAC', 'sat[0].satRadio.receiver'),
    'uplink_start': ('VDE-SAT DC', 'ship[0].satRadio.transmitter'),
    'satellite_receipt': ('VDE-SAT segment indication', 'sat[0].satApp'),
    'relay_accepted': ('observation bundle request', 'groundRelay.agent'),
    'sat_outcome': ('VDE-SAT service outcome', 'gateway.app[0]'),
    'shore_delivery': ('bundle delivery', 'shore.app[1]'),
}


def identity(lines):
    header = {}
    for line in lines:
        if line.startswith("run "):
            header['run'] = line.split()[1]
        elif line.startswith(('attr configname ', 'attr runnumber ', 'attr seedset ', 'attr network ')):
            _, key, value = line.split()
            header[key] = value
    return header


def vector(lines, module, name):
    suffix = f" {PREFIX}{module} {name}:vector ETV"
    number, = [line.split()[1] for line in lines if line.startswith('vector ') and line.endswith(suffix)]
    return [(float(t), int(value)) for line in lines if line.startswith(number + '\t')
            for _, _, t, value in [line.split()]]


def deployment(params):
    # OMNeT++ stores XML as a quoted NED expression within a quoted scalar field.
    def xml(key):
        value = json.loads(params[key])
        return ET.fromstring(value.removeprefix("xml('").removesuffix("')").replace(r"\n", "\n"))

    track = [[int(sample.get(k)) for k in ('time', 'x', 'y', 'z')]
             for sample in xml(('sat[0].mobility', 'trajectory')).findall('sample')]
    ship = [int(params['ship[0].mobility', 'initial' + k].removesuffix('m')) for k in 'XYZ']
    board, = xml(('sat[0].satMac', 'bulletins')).findall('board')
    start = int(board.get('start'))
    end = start + 60 * int(board.get('lifetime'))
    contact = json.loads(json.loads(params['groundRelay.app[0]', 'contacts']))
    peer, opened, closed = map(float, contact.split())
    if (start, end, peer, opened, closed) != (60, 120, 0, 110, 160):
        raise ValueError('The satellite schedule or shore contact has changed')
    geometry = dict(coordinates='ECEF metres, prescribed linear trajectory', ship=ship, satellite_track=track)
    return geometry, dict(satellite_board=[start, end], ground_contact=[opened, closed])


def run(config, directory):
    command = ['ardora', '--release', '-u', 'Cmdenv', '-c', config, '-r', '0',
               '--result-dir=' + str(directory), '--cmdenv-express-mode=false']
    result = subprocess.run(command, cwd=HERE, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    if result.returncode or 'Simulation time limit reached -- at t=160s' not in result.stdout:
        raise RuntimeError(f'{config}: unexpected termination\n{result.stdout}')
    sca = (directory / f'{config}-#0.sca').read_text().splitlines()
    vec = (directory / f'{config}-#0.vec').read_text().splitlines()
    header = identity(sca)
    expected = dict(configname=config, runnumber='0', seedset='0', network='VdesConstellationDtn')
    if (header != identity(vec) or any(header.get(k) != v for k, v in expected.items())
            or f"Assigned runID={header['run']}" not in result.stdout):
        raise RuntimeError(f'{config}: inconsistent result identity: {header}')
    params, scalars = {}, {}
    for line in sca:
        if line.startswith(('par ', 'scalar ')):
            kind, module, name, value = line.split(maxsplit=3)
            target = params if kind == 'par' else scalars
            target[module.removeprefix(PREFIX), name] = value
    metrics = {}
    for key, path in METRICS.items():
        # MarineSatMultiBearerGateway emits a satResult counter only for observed codes.
        metrics[key] = int(scalars.get(path, 0) if key == 'sat_interrupted' else scalars[path])
    event_lines = re.findall(r'^\*\* Event #\d+\s+t=([\d.]+)\s+on (.*?) \([^\n]*?\)\s+in ([^ ]+)', result.stdout, re.M)
    events = []
    for kind, (message, module) in EVENTS.items():
        matches = [float(t) for t, msg, mod in event_lines
                   if msg == message and mod == PREFIX + module and float(t) > 0]
        if len(matches) > 1:
            raise RuntimeError(f'{config}: multiple {kind} events: {matches}')
        if matches:
            events.append({'time': matches[0], 'kind': kind})
    transitions = vector(vec, 'ship[0].satMac', 'activeSatelliteId')
    if transitions != [(62.391668158, 1), (120.0, 0)]:
        raise RuntimeError(f'{config}: unexpected schedule {transitions}')
    # Match radio state changes to named access and data packets in the event log.
    tx = vector(vec, 'ship[0].satRadio.transmitter', 'transmissionState')
    starts = [t for t, state in tx if state == 2]
    observed = [e['time'] for e in events if e['kind'] in ('access_start', 'uplink_start')]
    if starts != observed:
        raise RuntimeError(f'{config}: transmitter starts {starts} disagree with packet events {observed}')
    events += [{'time': t, 'kind': 'schedule_acquired' if value else 'schedule_ended'} for t, value in transitions]
    return {'config': config, 'events': sorted(events, key=lambda x: (x['time'], x['kind'])), 'metrics': metrics}, params


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true', help='compare fresh runs against trace.json')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='ardora-last-light-') as tmp:
        runs, params = {}, {}
        for name in ('early', 'late'):
            directory = Path(tmp) / name
            directory.mkdir()
            runs[name], params[name] = run('LastLight' + name.title(), directory)
    early, late = params['early'], params['late']
    changed = {key for key in early.keys() | late.keys() if early.get(key) != late.get(key)}
    source = ('source.app[0]', 'startTime')
    if changed != {source} or (early[source], late[source]) != ('64s', '119s'):
        raise ValueError(f'Unexpected differences in effective parameters: {changed}')
    geometry, schedule = deployment(early)
    expected = {
        'early': dict(generated=1, sat_submitted=1, sat_success=1, sat_failure=0,
                      sat_interrupted=0, satellite_receipts=1, relay_accepted=1,
                      relay_udp_submitted=1, shore_unique=1),
        'late': dict(generated=1, sat_submitted=1, sat_success=0, sat_failure=1,
                     sat_interrupted=1, satellite_receipts=0, relay_accepted=0,
                     relay_udp_submitted=0, shore_unique=0),
    }
    for name in runs:
        if runs[name]['metrics'] != expected[name]:
            raise RuntimeError(f'{name}: unexpected metrics {runs[name]["metrics"]}')
        kinds = {event['kind'] for event in runs[name]['events']}
        required = {'generated', 'submitted', 'access_start', 'access_arrival',
                    'sat_outcome', 'schedule_acquired', 'schedule_ended'}
        if name == 'early':
            required |= {'uplink_start', 'satellite_receipt', 'relay_accepted', 'shore_delivery'}
        if kinds != required:
            raise RuntimeError(f'{name}: unexpected events {kinds}')
    data = {
        'title': 'Last Light', 'time_unit': 's', 'duration': 160,
        'geometry': geometry, 'schedule': schedule,
        'runs': runs,
    }
    output = json.dumps(data, indent=2, sort_keys=True) + '\n'
    target = HERE / 'trace.json'
    if args.check:
        if target.read_text() != output:
            raise SystemExit('trace.json does not match fresh simulation runs')
        print('trace.json matches both fresh simulation runs')
    else:
        target.write_text(output)
        print(f'Wrote {target}')


if __name__ == '__main__':
    main()
