# SPDX-License-Identifier: LGPL-3.0-or-later
"""Generate and validate a synthetic 136-bit BPSK waveform PER profile."""
import argparse
import csv
import json
import math
from pathlib import Path
import numpy as np

BITS, SAMPLES = 136, 8
RATE, BANDWIDTH = 13600, 13600
TRAIN, HOLDOUT = 10000, 5000
LEVELS = np.arange(2, 9, dtype=float)


def outcomes(rng, db, count):
    # Rectangular BPSK waveform, coherent integrate-and-dump detector.
    # Unit-energy bits, independent real Gaussian noise at eight samples/bit.
    # Variance per sample yields N0/2 after normalized matched filtering.
    sigma = math.sqrt(SAMPLES/(2*10**(db/10)))
    errors = 0
    for start in range(0, count, 250):
        n = min(250, count-start)
        bits = rng.integers(0, 2, (n, BITS), dtype=np.int8)
        symbols = 2*bits.astype(float)-1
        noise = rng.normal(0, sigma, (n, BITS, SAMPLES))
        detected = symbols + noise.mean(axis=2) > 0
        errors += np.any(detected != bits, axis=1).sum()
    return int(errors)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    train, holdout = np.random.default_rng(3491), np.random.default_rng(3492)
    rows = []
    # Whole-band linear SNIR = Eb/N0 * bit_rate / noise_bandwidth.
    shift = 10*math.log10(RATE/BANDWIDTH)
    for db in LEVELS:
        a, b = outcomes(train, db, TRAIN), outcomes(holdout, db, HOLDOUT)
        estimate, observed = a/TRAIN, b/HOLDOUT
        bound = 6*math.sqrt(max(estimate*(1-estimate), 1/TRAIN)*(1/TRAIN+1/HOLDOUT))+2/HOLDOUT
        if abs(estimate-observed) > bound:
            raise ValueError('holdout outside fixed six-sigma comparison')
        rows.append((float(db), db+shift, a, b, estimate, observed, bound))
    if not all(rows[i][4] >= rows[i+1][4] for i in range(len(rows)-1)):
        raise ValueError('nonmonotone fit')
    # Independent midpoint frames test the interpolated table, not just knots.
    midpoint_rng = np.random.default_rng(3493)
    midpoints = []
    for i in range(len(rows)-1):
        db = (rows[i][0]+rows[i+1][0])/2
        errors = outcomes(midpoint_rng, db, HOLDOUT)
        observed = errors/HOLDOUT
        estimate = (rows[i][4]+rows[i+1][4])/2
        # 0.02 permits interpolation bias in addition to finite trial noise.
        bound = 6*math.sqrt(max(estimate*(1-estimate), 1/TRAIN)*(1/TRAIN+1/HOLDOUT))+.02
        if abs(estimate-observed) > bound:
            raise ValueError('midpoint holdout outside fixed comparison')
        midpoints.append((db, errors, estimate, observed, bound))
    with (args.output/'waveform-per.csv').open('w', newline='') as f:
        writer=csv.writer(f); writer.writerow(['snir_db','per'])
        writer.writerows((f'{row[1]:.12f}', f'{row[4]:.12f}') for row in rows)
    metadata = '''schema=acoustic-per-v1
profileId=bpsk-136
conditioning=conditional-on-attempt
snirUnits=dB
statistic=mean
centerFrequencyHz=11520
bandwidthHz=13600
bitrateBps=13600
payloadBits=40
frameBits=136
modulation=BPSK
encoding=uncoded
channel=stationary-awgn
window=whole
sensitivityConvention=synthetic-equivalent-power
provenance=synthetic-bpsk-waveform-integration
license=fixture
toolVersion=waveform-fit-v1
seed=3491
trials=10000
uncertainty=independent-5000-holdout-per-knot
'''
    (args.output/'waveform-profile.txt').write_text(metadata)
    print(json.dumps({'trainingSeed':3491, 'holdoutSeed':3492, 'trainingFramesPerLevel':TRAIN,
        'holdoutFramesPerLevel':HOLDOUT, 'fields':['ebnoDb','snirDb','trainErrors','holdoutErrors','fit','holdout','tolerance'],
        'rows':rows, 'midpointSeed':3493, 'midpointFields':['ebnoDb','holdoutErrors','interpolated','holdout','tolerance'], 'midpoints':midpoints}, indent=2))

if __name__ == '__main__': main()
