#!/usr/bin/env python3
import csv
import struct
import sys
from pathlib import Path

def require(ok, message):
    if not ok:
        raise ValueError(message)


root = Path(sys.argv[1])
wire = struct.pack('!BIQQH10s', 1, 42, 0, 63_000_000_000, 10, b'1234567890').hex()
for case, opening, delivered in [('AcousticLtp', 68, 1), ('AcousticLtpGap', 80, 1), ('AcousticLtpExpired', 115, 0), ('AcousticTcp', 68, 1), ('AcousticTcpDelayed', 80, 1), ('AcousticTcpExpired', 115, 0)]:
    with (root / f'{case}-dtn.csv').open(newline='') as stream:
        rows = list(csv.DictReader(stream))
    for event in ('sent', 'admission', 'handoff'):
        matched = [r for r in rows if r['event'] == event]
        require(len(matched) == 1 and matched[0]['wire_hex'] == wire, (case, "observation identity or timing"))
        require(matched[0]['source_id'] == '42' and matched[0]['sequence'] == '0', (case, "observation identity or timing"))
    require(next(r for r in rows if r['event'] == 'sent')['bearer'] == 'acoustic', (case, "observation identity or timing"))
    handoff = next(r for r in rows if r['event'] == 'handoff')
    require(handoff['bearer'] == 'dtn' and int(handoff['time_ticks']) == 64 * 10**12, (case, "observation identity or timing"))
    receipts = [r for r in rows if r['event'] == 'receipt']
    require(len(receipts) == delivered, (case, "observation identity or timing"))
    if delivered:
        require(receipts[0]['wire_hex'] == wire and opening * 10**12 < int(receipts[0]['time_ticks']) < (opening + 1) * 10**12, (case, "observation identity or timing"))
    scalars = {}
    for line in (root / f'{case}.sca').read_text().splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[0] == 'scalar':
            scalars[(parts[1], parts[2])] = parts[3]
    tcp = case.startswith('AcousticTcp')
    network = 'TcpObservation.' if tcp else 'UnifiedObservation.'
    checks = [('shore.agent', 'delivered', delivered), ('gateway.agent', 'accepted', 1),
              ('gateway.agent', 'expired', 1), ('gateway.agent', 'storedRecords', 0)]
    if tcp:
        checks.append(('gateway.app[1]', 'sentSegments', 6*delivered))
    require(all(r['scale_exp']=='-12' for r in rows), (case,'time scale'))
    checks += [('gateway.app[1]', 'acknowledged', delivered), ('shore.app[1]', 'received', delivered)] if tcp else [('gateway.app[1]', 'ltpAttempts', delivered), ('gateway.app[1]', 'ltpConfirmed', delivered)]
    for module, key, value in checks:
        require(scalars[(network + module, key)] == str(value), (case, module, key))
    print(f'{case}: original bytes and convergence-layer outcome verified')
