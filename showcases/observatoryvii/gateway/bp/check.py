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
cases = [('AcousticFragments', 1), ('AcousticFragmentsExpired', 0), ('AcousticReport', 1),
         ('AcousticReportExpired', 0), ('AcousticReportDisabled', 1)]
for case, delivered in cases:
    with (root / f'{case}-dtn.csv').open(newline='') as stream:
        rows = list(csv.DictReader(stream))
    require(all(r['scale_exp']=='-12' for r in rows), (case,'time scale'))
    for event in ('sent', 'admission', 'handoff'):
        matched = [r for r in rows if r['event'] == event]
        require(len(matched) == 1 and matched[0]['wire_hex'] == wire, (case, "observation identity or timing"))
        require(matched[0]['source_id'] == '42' and matched[0]['sequence'] == '0', (case, "observation identity or timing"))
    require(next(r for r in rows if r['event'] == 'sent')['bearer'] == 'acoustic', (case, "observation identity or timing"))
    require(next(r for r in rows if r['event'] == 'handoff')['bearer'] == 'dtn', (case, "observation identity or timing"))
    receipts = [r for r in rows if r['event'] == 'receipt']
    require(len(receipts) == delivered, (case, "observation identity or timing"))
    if delivered:
        require(receipts[0]['wire_hex'] == wire and 68*10**12 < int(receipts[0]['time_ticks']) < 69*10**12, (case, "observation identity or timing"))
    scalars = {}
    for line in (root / f'{case}.sca').read_text().splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[0] == 'scalar':
            scalars[(parts[1], parts[2])] = parts[3]
    def check(module, key, expected):
        require(scalars[('UnifiedObservation.' + module, key)] == str(expected), (case, module, key))
    check('shore.agent', 'delivered', delivered)
    if case.startswith('AcousticFragments'):
        check('gateway.agent', 'accepted', 4)
        check('gateway.agent', 'udpSubmitted', 4 * delivered)
        check('shore.agent', 'reassembledDelivered', delivered)
    else:
        check('gateway.agent', 'udpSubmitted', delivered)
        check('shore.agent', 'udpSubmitted', int(case == 'AcousticReport'))
        if case != 'AcousticReportDisabled':
            check('shore.agent', 'deliveryReportsGenerated', delivered)
            check('gateway.agent', 'deliveryReportsReceived', delivered)
            check('gateway.agent', 'retiredDeliveredBundles', delivered)
    print(f'{case}: original bytes and BP outcomes verified')
