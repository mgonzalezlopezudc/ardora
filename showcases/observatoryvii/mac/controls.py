#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent packet, retry and TDMA timing controls for the comparison."""
import argparse
import math
import shlex
import subprocess
from pathlib import Path
from benchmark import ROOT, HERE, parse_scalars


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--library-dir', type=Path, required=True, help='benchmark output containing the shared library')
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--mode', choices=('release', 'debug'), default='release')
    args = p.parse_args()
    out = args.output.resolve(); out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()): p.error('output directory must be empty')

    def run(name, profile, options):
        target = out/name; target.mkdir()
        cmd = [str(ROOT/'bin/ardora'), '--'+args.mode, '-l', str(args.library_dir.resolve()/'ObviiMac'),
               '-u', 'Cmdenv', '-f', str(HERE/'omnetpp.ini'), '-c', 'Vii'+profile,
               '-r', '0', '--result-dir='+str(target), *options]
        (target/'command.txt').write_text(shlex.join(cmd)+'\n')
        with (target/'run.log').open('w') as stream:
            subprocess.run(cmd, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT, check=True)
        if 'Simulation time limit reached' not in (target/'run.log').read_text():
            raise ValueError(f'{name}: unexpected termination')
        return parse_scalars(next(target.glob('*.sca'))), next(target.glob('*.vec'))

    single = ['--*.sensorA.app[0].offerCount=1', '--*.sensorB.app[0].offerCount=0']
    for profile in ('Aloha', 'Distance', 'Tone', 'Fama', 'Tdma', 'Uwan'):
        data, _ = run(profile+'-lost-ack', profile, single + ['--*.sensorA.app[0].dropFirstAck=true'])
        def v(node, key): return data[node+'.app[0]', key]
        if not (v('sink','delivered') == 1 and v('sink','duplicates') >= 1 and
                v('sensorA','acknowledged') == 1 and v('sensorA','retries') >= 1 and v('sensorA','queued') == 0):
            raise ValueError(f'{profile}: lost-ACK recovery failed')
    data, vector = run('tdma-slots', 'Tdma', [])
    ids, starts, receipt_id, receipt_delays = {}, [], None, []
    for line in vector.read_text().splitlines():
        if line.startswith('vector '):
            _, number, module, name, *_ = shlex.split(line)
            if name == 'receiptDelay:vector' and '.sink.app[0]' in module:
                receipt_id = int(number)
            if name == 'transmissionState:vector' and module.endswith('.wlan[0].radio'):
                for node, phase in (('sink', 0), ('sensorA', 1), ('sensorB', 2)):
                    if '.'+node+'.' in module: ids[int(number)] = phase
        elif line and line[0].isdigit():
            fields = line.split(); n = int(fields[0])
            if n == receipt_id:
                receipt_delays.append(float(fields[3]))
            if n in ids and int(float(fields[3])) == 2:
                time = float(fields[2]); starts.append((time, ids[n]))
    if len(starts) != 16 or any(abs(t % 3 - phase) > 1e-8 for t, phase in starts):
        raise ValueError(f'TDMA transmissions did not occupy their assigned slots: {starts}')
    if len({t for t, _ in starts}) != len(starts): raise ValueError('TDMA slot reused')
    propagation = math.hypot(38, 50) / 1500
    expected = [1 + .4125 + propagation, 2 - .35 + .4125 + propagation]
    if len(receipt_delays) != 8 or any(abs(a-b) > 2e-9 for a, b in zip(receipt_delays[:2], expected)):
        raise ValueError(f'TDMA first receipt timing differs from geometry: {receipt_delays}')

    empty, _ = run('empty', 'Tdma', ['--*.sensor*.app[0].offerCount=0'])
    if any(empty[node+'.app[0]', key] != 0 for node, key in (('sensorA','offered'), ('sensorB','offered'), ('sink','delivered'))):
        raise ValueError('zero-offer control produced traffic')

    geometry = ['--*.sensorA.mobility.initialX=-70m', '--*.sensorB.mobility.initialX=70m',
                '--*.sensor*.mobility.initialZ=0m', '--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-60dBm']
    near, _ = run('hidden-near', 'Aloha', single + geometry)
    far_target = ['--*.sensorB.app[0].sink=true', '--*.sensorB.app[0].nodeId=1',
                  '--*.sensorA.app[0].destination="sensorB"', '--*.sink.app[0].sink=false',
                  '--*.sink.app[0].offerCount=0']
    far, _ = run('hidden-far', 'Aloha', single + geometry + far_target)
    open_geometry = [option.replace('-60dBm', '-100dBm') for option in geometry]
    far_open, _ = run('hidden-far-open', 'Aloha', single + open_geometry + far_target)
    if near['sink.app[0]', 'delivered'] != 1 or far['sensorB.app[0]', 'delivered'] != 0 or far_open['sensorB.app[0]', 'delivered'] != 1:
        raise ValueError('isolated 70 m and 140 m decoding controls failed')
    print('Lost-ACK recovery, TDMA slot timing, zero offers and isolated hidden-geometry controls passed.')


if __name__ == '__main__': main()
