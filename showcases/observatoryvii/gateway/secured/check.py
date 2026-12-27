#!/usr/bin/env python3
"""Check actual observation bytes at the protected bundle's receiving application."""
import csv
import struct
import sys
from pathlib import Path

root = Path(sys.argv[1])
case = 'AcousticSecured'
wire = struct.pack('!BIQQH10s', 1, 42, 0, 63_000_000_000, 10, b'1234567890').hex()
with (root / f'{case}-dtn.csv').open(newline='') as stream:
    rows = list(csv.DictReader(stream))
for event in ('sent', 'admission', 'handoff', 'receipt'):
    matches = [r for r in rows if r['event'] == event]
    if len(matches) != 1 or any(matches[0][key] != value for key, value in
                                [('wire_hex', wire), ('source_id', '42'), ('sequence', '0'), ('scale_exp', '-12')]):
        raise ValueError(f'{event}: observation identity differs')
    row = matches[0]
    if event == 'sent' and (row['bearer'] != 'acoustic' or int(row['time_ticks']) != 63 * 10**12):
        raise ValueError('unexpected acoustic source')
    if event == 'handoff' and (row['bearer'] != 'dtn' or row['ready_mask'] != '8' or int(row['time_ticks']) != 64 * 10**12):
        raise ValueError('unexpected bundle handoff')
    if event == 'receipt' and not 68 * 10**12 < int(row['time_ticks']) < 69 * 10**12:
        raise ValueError('unexpected shore receipt time')
if rows[-1]['event'] != 'finished' or int(rows[-1]['time_ticks']) != 123 * 10**12:
    raise ValueError('unexpected simulation horizon')
lines = (root / f'{case}.sca').read_text().splitlines()
for item in ('attr configname AcousticSecured', 'attr runnumber 0',
             'attr network ardora.showcases.observatoryvii.gateway.secured.SecuredObservation'):
    if item not in lines:
        raise ValueError(f'unexpected run: {item}')
scalars = {}
for line in lines:
    fields = line.split()
    if len(fields) == 4 and fields[0] == 'scalar':
        scalars[(fields[1], fields[2])] = fields[3]
for module, name, value in [('gateway.agent', 'accepted', 1), ('gateway.agent', 'udpSubmitted', 1),
                            ('gateway.app[1]', 'submitted', 1), ('gateway.app[1]', 'submittedBytes', 228),
                            ('shore.app[1]', 'received', 1), ('shore.agent', 'accepted', 1),
                            ('shore.agent', 'refused', 0), ('shore.agent', 'delivered', 1)]:
    if scalars.get(('SecuredObservation.' + module, name)) != str(value):
        raise ValueError(f'unexpected scalar {module}.{name}')
print('AcousticSecured: source, buoy and shore observation bytes and protected BP delivery verified')
