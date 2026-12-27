#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check required vector identities, including profiles with zero deliveries."""
import argparse
import csv
from pathlib import Path
import shlex

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('output', type=Path)
a = p.parse_args()
rows = list(csv.DictReader((a.output/'results.csv').open()))
for row in rows:
    directory = a.output / f"{row['profile']}-{row['case']}-{row['seed']}"
    vectors = list(directory.glob('*.vec'))
    if len(vectors) != 1: raise ValueError(f'{directory}: expected one vector file')
    identities = set()
    for line in vectors[0].read_text().splitlines():
        if line.startswith('vector '):
            _, _, module, name, *_ = shlex.split(line)
            identities.add((module, name))
    prefix = 'AcousticAccessComparison.'
    expected = {(prefix+node+'.app[0]', 'readingDelay:vector') for node in ('sensorA', 'sensorB')}
    expected.add((prefix+'sink.app[0]', 'receiptDelay:vector'))
    for node in ('sensorA', 'sensorB', 'sink'):
        expected.add((prefix+node+'.wlan[0].radio.energyConsumer', 'powerConsumption:vector'))
        if row['profile'] == 'Tone':
            expected.add((prefix+node+'.wlan[0].tone.radio.energyConsumer', 'powerConsumption:vector'))
    missing = expected - identities
    if missing: raise ValueError(f'{directory}: missing required vectors {missing}')
print(f'Required delay and radio-power vector identities present in all {len(rows)} runs.')
