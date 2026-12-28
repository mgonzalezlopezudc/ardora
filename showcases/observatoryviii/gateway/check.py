#!/usr/bin/env python3
"""Validate observation identity, final consumption, and protocol counters."""
import csv
import struct
import sys
from pathlib import Path

root = Path(sys.argv[1])
wire = struct.pack('!BIQQH10s', 1, 42, 0, 63_000_000_000, 10, b'1234567890').hex()
cases = {
    'ProtectedLtp': ('SecuredObservation', 1),
    'ProtectedLtpExpired': ('SecuredObservation', 0),
    'ProtectedLtpWrongKey': ('SecuredObservation', 0),
    'ProtectedTcp': ('ProtectedObservation', 1),
    'ProtectedTcpRestart': ('RestartObservation', 1),
    'FragmentTcp': ('TcpObservation', 1),
    'FragmentTcpExpired': ('TcpObservation', 0),
    'ReactiveTimeout': ('UnifiedObservation', 1),
    'ReactiveConfirmed': ('UnifiedObservation', 1),
    'ReactiveClosed': ('UnifiedObservation', 0),
}

def check(condition, message):
    if not condition:
        raise ValueError(message)

events = []
observed = []
for case, (network, delivered) in cases.items():
    base = root / case
    is_reactive = case.startswith('Reactive')
    with (base / (case + ('.csv' if is_reactive else '-dtn.csv'))).open(newline='') as f:
        rows = list(csv.DictReader(f))
    events.extend(dict(case=case,**row) for row in rows)
    for row in rows:
        if row['event'] in ('sent', 'admission', 'handoff', 'receipt'):
            check((row['wire_hex'], row['source_id'], row['sequence'], row['scale_exp']) ==
                  (wire, '42', '0', '-12'), (case, row))
    for event in ('sent', 'admission', 'handoff'):
        check(any(r['event'] == event for r in rows), (case, event))
    check(next(r for r in rows if r['event'] == 'sent')['bearer'] == 'acoustic', case)
    receipts = [r for r in rows if r['event'] == 'receipt']
    check(len(receipts) == delivered, (case, 'receipts', len(receipts)))
    if receipts:
        check(64 * 10**12 < int(receipts[0]['time_ticks']) < 113 * 10**12,
              (case, 'receipt outside original lifetime'))
    check(rows[-1]['event'] == 'finished' and int(rows[-1]['time_ticks']) == 123 * 10**12, (case, 'horizon'))
    lines = (base / f'{case}.sca').read_text().splitlines()
    check(f'attr configname {case}' in lines and 'attr runnumber 0' in lines and
          'config seed-set 0' in lines, (case, 'run identity'))
    scalars = {}
    for line in lines:
        parts = line.split()
        if len(parts) == 4 and parts[0] == 'scalar':
            scalars[(parts[1], parts[2])] = parts[3]
    def scalar(module, name, expected):
        value = scalars.get((network + '.' + module, name))
        observed.append(dict(case=case,module=module,scalar=name,value=value))
        check(value == str(expected), (case, module, name, value, expected))
    if is_reactive:
        scalar('gateway.app[2]', 'retained', 1)
        scalar('gateway.app[2]', 'retries', int(case != 'ReactiveConfirmed'))
        scalar('gateway.app[2]', 'confirmedBeforeTimeout', int(case == 'ReactiveConfirmed'))
        scalar('gateway.app[0]', 'vdeSubmitted', 1)
        scalar('gateway.app[0]', 'vdeCompletedSuccess', 1)
        scalar('gateway.app[0]', 'satSubmitted', int(case == 'ReactiveTimeout'))
        scalar('shore.app[0]', 'unique', delivered)
        admissions = [int(r['time_ticks']) for r in rows if r['event']=='admission']
        check(len(admissions)==(1 if case=='ReactiveConfirmed' else 2), (case,'retry count'))
        if case!='ReactiveConfirmed':
            check(admissions[1]==69*10**12, (case,'retry time'))
        if case=='ReactiveClosed':
            check(any(r['event']=='queue' and r['result']=='0' and int(r['time_ticks'])==113*10**12
                      for r in rows), (case,'original deadline'))
        handoffs = [r for r in rows if r['event'] == 'handoff']
        check(handoffs[0]['bearer'] == 'ter' and int(handoffs[0]['time_ticks']) == 64 * 10**12, case)
        if case == 'ReactiveTimeout':
            check(len(handoffs) == 2 and handoffs[1]['bearer'] == 'sat' and
                  int(handoffs[1]['time_ticks']) == 70 * 10**12, case)
            check(int(receipts[0]['time_ticks']) > int(handoffs[1]['time_ticks']), case)
        if case == 'ReactiveClosed': scalar('gateway.app[0]', 'expiredInQueue', 1)
    else:
        scalar('shore.agent', 'delivered', delivered)
        if case.startswith('Fragment'):
            scalar('gateway.agent', 'accepted', 4)
            scalar('gateway.app[1]', 'acknowledged', 4 * delivered)
            scalar('shore.app[1]', 'received', 4 * delivered)
            scalar('gateway.app[1]', 'sentSegments', 20 * delivered)
            if case == 'FragmentTcpExpired':
                scalar('gateway.agent', 'expired', 4)
        elif case.startswith('ProtectedLtp'):
            scalar('gateway.app[1]', 'ltpConfirmed', int(case != 'ProtectedLtpExpired'))
            scalar('shore.agent', 'refused', int(case == 'ProtectedLtpWrongKey'))
            if case == 'ProtectedLtpExpired':
                scalar('gateway.app[1]', 'ltpAttempts', 0)
                scalar('gateway.app[1]', 'ltpDeferred', 1)
            if case == 'ProtectedLtp':
                scalar('gateway.app[1]', 'ltpAttempts', 2)
                scalar('shore.app[1]', 'ltpRepeatedCheckpoints', 1)
        else:
            scalar('gateway.app[1]', 'acknowledged', 1)
            scalar('gateway.app[1]', 'sentSegments', 18 if case == 'ProtectedTcpRestart' else 15)
            if case == 'ProtectedTcpRestart':
                scalar('gateway.app[1]', 'started', 3)
                scalar('shore.app[1]', 'started', 3)
    print(f'{case}: identity, outcome and counters verified')

for name, data in (('events',events),('counters',observed)):
    with (root/(name+'.csv')).open('w',newline='') as stream:
        writer=csv.DictWriter(stream,fieldnames=data[0],lineterminator='\n')
        writer.writeheader()
        writer.writerows(data)
