#!/usr/bin/env python3
"""Translate IV records and independently check the standalone C++ replay."""
import csv
import math
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
IV = ROOT / 'audit/ocean/iv/window/sites.csv'
BELLHOP = ROOT / 'tests/module/data/acoustic-generated/relay/playback/links.csv'

def invoke(executable, lines, ok=True):
    p = subprocess.run([executable], input=''.join(x + '\n' for x in lines), text=True, capture_output=True, check=False)
    if (p.returncode == 0) != ok:
        raise AssertionError(f'endpoint exit {p.returncode}: {p.stderr}')
    return p.stdout.splitlines()

def validate_iv(r):
    site, vehicle = int(r['site']), int(r['vehicle'])
    wire = bytes.fromhex(r['wire_hex'])
    if len(wire) != 36 or int.from_bytes(wire[4:8], 'big') != site:
        raise ValueError('wire identity mismatch')
    a, b = float(r['offered_s']), float(r['collected_s'])
    if not (1 <= site <= 1024 and 1 <= vehicle <= 16 and math.isfinite(a) and math.isfinite(b) and 0 <= a <= b < 1200):
        raise ValueError('invalid identity or time')
    if int.from_bytes(wire[16:24], 'big') / 1e9 != a:
        raise ValueError('wire offer time mismatch')
    return site, vehicle, a, b

def main():
    if len(sys.argv) != 2 or not Path(sys.argv[1]).is_absolute():
        raise SystemExit('usage: peer.py /absolute/path/to/peer_executable')
    executable = sys.argv[1]
    with IV.open(newline='') as f:
        rows = list(csv.DictReader(f))
    lines = []
    for r in rows:
        site, vehicle, a, b = validate_iv(r)
        lines.append(f'I {site} {vehicle} {a:.9f} {b:.9f}')
    if sorted(int(r['site']) for r in rows) != list(range(1,513)):
        raise ValueError('IV source inventory')
    for mismatch in [dict(rows[0], site='2'), dict(rows[0], offered_s='3')]:
        try:
            validate_iv(mismatch)
        except ValueError:
            pass
        else:
            raise AssertionError('wire mismatch accepted')
    replies = invoke(executable, lines)
    assert len(replies) == len(rows) == 512
    for r, reply in zip(rows, replies):
        kind, site, vehicle, delay, receipts, duplicates, energy = reply.split()
        assert kind == 'I' and int(site) == int(r['site']) and int(vehicle) == int(r['vehicle'])
        assert math.isclose(float(delay), float(r['collected_s'])-float(r['offered_s']), rel_tol=0, abs_tol=1e-12)
        assert (int(receipts), int(duplicates)) == (1, 0) and math.isclose(float(energy), .001)
    with BELLHOP.open(newline='') as f:
        paths = list(csv.DictReader(f))
    records = [f"B {r['tx_id']} {r['rx_id']} {r['time_s']} {r['frequency_hz']} {r['delay_s']}" for r in paths]
    replies = invoke(executable, records)
    assert len(replies) == len(paths) == 18
    for r, reply in zip(paths, replies):
        kind, tx, rx, epoch, frequency, arrival = reply.split()
        assert (kind, tx, rx) == ('B', r['tx_id'], r['rx_id'])
        assert float(epoch) == float(r['time_s']) and float(frequency) == float(r['frequency_hz'])
        assert math.isclose(float(arrival), float(r['time_s']) + float(r['delay_s']), rel_tol=0, abs_tol=1e-12)
    result = invoke(executable, ['D 1 1 60 61'])[0].split()
    assert result[:3] == ['D', '1', '1'] and float(result[3]) == 1 and result[4:6] == ['1', '1'] and math.isclose(float(result[6]), .002)
    for bad in ['I 1 1 60', 'I 0 1 60 61', 'I 1 17 60 61', 'I 1 1 61 60', 'I 1 1 60 1200', 'I 1 1 nan 61', 'I 1 1 60 61 extra', 'B source source 0 9440 .07', 'B fake sink 0 9440 .07', 'B source sink 1 9440 .07', 'B source sink 0 1000 .07', 'B source sink 0 9440 -1']:
        invoke(executable, [bad], ok=False)
    print(f'IV: {len(rows)} identities and contact delays through Service.finish; duplicate: one receipt, two energy debits')
    print(f'BELLHOP: {len(paths)} directional frequency/epoch delays replayed separately; 14 malformed/time/identity negatives rejected')
    print('Both inputs are simulation outputs; no field or hardware interoperability claim.')

if __name__ == '__main__':
    main()
