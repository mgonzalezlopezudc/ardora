#!/usr/bin/env python3
"""Run paired, bounded native JANUS recordings; see campaign.md."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import itertools
import json
import math
import os
from pathlib import Path
import struct
import subprocess

import numpy as np

from annex_vectors import bits, frame
from matrix import BANDS, FRAME
from modem import transmit
from stats import wilson

ROOT = Path(__file__).resolve().parents[2]
CONDITIONS = ('baseline', 'mobility', 'multipath', 'interference', 'noise')
SNRS = (-21, -18, -12)


def chat(length):
    text = bytes((65 + i % 26 for i in range(length)))
    # The 7-bit size field holds exponent=0 and cargo length minus one.
    application = bits((7, length + 1), (8, 17), (8, 9), (3, 0))
    return bytes.fromhex(frame(11, 2, application, ''.join(f'{c:08b}' for c in text)))


FRAMES = {'baseline': FRAME, 'chat-1': chat(1), 'chat-8': chat(8), 'chat-24': chat(24)}


def recording(first, packet, condition, snr, seed):
    tones = transmit(packet)
    n = len(tones) * 300
    t = np.arange(n, dtype=float)
    variation = .005 if condition == 'mobility' else 0.
    source = t + variation * n / (2 * np.pi) * (1 - np.cos(2 * np.pi * t / n))
    chip = np.minimum((source / 300).astype(int), len(tones) - 1)
    phase = np.cumsum(2 * np.pi * (first + tones[chip]) / 300 *
                      (1 + variation * np.sin(2 * np.pi * t / n)))
    signal = np.cos(phase)
    onset = 300 + seed % 50
    y = np.zeros(n + onset + 900)
    if condition != 'noise':
        y[onset:onset+n] = signal
        if condition == 'multipath':
            y[onset+150:onset+150+n] += .6 * signal
    rng = np.random.default_rng(seed)
    y += rng.normal(0, math.sqrt(.5 * 10**(-snr / 10)), len(y))
    if condition == 'interference':
        y += np.cos(2 * np.pi * (first + 13) * np.arange(len(y)) / 300)
    return y, onset


def run_batch(batch, cases, work, recovery=False):
    directory = work / f'batch-{batch:06d}'
    directory.mkdir()
    source, output = directory / 'samples.bin', directory / 'decisions.txt'
    with source.open('wb') as stream:
        for case in cases:
            y, _ = recording(case['first_bin'], FRAMES[case['frame']], case['condition'], case['snr_db'], case['seed'])
            stream.write(struct.pack('=IIII', len(y), case['first_bin'], case['spacing_hz'], int(case['condition'] == 'multipath')))
            y.astype('=f8').tofile(stream)
    env = dict(os.environ, JANUS_CAMPAIGN_INPUT=str(source), JANUS_CAMPAIGN_OUTPUT=str(output))
    if recovery:
        env['JANUS_CAMPAIGN_RECOVERY'] = '1'
    else:
        env.pop('JANUS_CAMPAIGN_RECOVERY', None)
    env.setdefault('MODE', 'release')
    with (directory / 'run.log').open('w') as log:
        subprocess.run([str(ROOT / 'tests/run-test'), str(ROOT / 'audit/janus/Campaign.test')],
                       env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    lines = output.read_text().splitlines()
    if len(lines) != 2 * len(cases):
        raise ValueError(f'{directory}: expected {2 * len(cases)} decisions, got {len(lines)}')
    rows = []
    receivers = ('coherent-adaptive', 'recovery') if recovery else ('reference', 'coherent-adaptive')
    for case, pair in zip(cases, zip(lines[::2], lines[1::2]), strict=True):
        for receiver, line in zip(receivers, pair, strict=True):
            fields = line.split()
            if len(fields) != 4:
                raise ValueError(f'{directory}: invalid decision {line!r}')
            decoded = b'' if fields[0] == '-' else bytes.fromhex(fields[0])
            expected = FRAMES[case['frame']] if case['condition'] != 'noise' else b''
            rows.append({**case, 'receiver': receiver, 'expected_hex': expected.hex(), 'decoded_hex': decoded.hex(),
                         'outcome': ('false-alarm' if decoded else 'reject') if not expected else
                                    ('match' if decoded == expected else 'wrong' if decoded else 'miss'),
                         'estimated_onset': float(fields[1]), 'estimated_scale': float(fields[2]), 'hits': int(fields[3])})
    source.unlink()  # Keep logs and decisions, not the large sample exchange.
    return rows


def write_csv(path, rows):
    with path.open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def summarize(rows, seed):
    result = []
    keys = ('band', 'frame', 'condition', 'snr_db')
    rng = np.random.default_rng(seed ^ 0x5a5a)
    for key, group_iter in itertools.groupby(rows, key=lambda x: tuple(x[k] for k in keys)):
        group = list(group_iter)
        a, b = group[::2], group[1::2]
        if any(x['trial'] != y['trial'] for x, y in zip(a, b, strict=True)):
            raise ValueError('Unpaired observations')
        event = 'false-alarm' if key[2] == 'noise' else 'match'
        x = np.array([r['outcome'] == event for r in a], dtype=int)
        y = np.array([r['outcome'] == event for r in b], dtype=int)
        n = len(x)
        # Resample whole pairs to preserve dependence between receiver decisions.
        diffs = y - x
        boot = np.mean(diffs[rng.integers(0, n, size=(2000, n))], axis=1)
        row = dict(zip(keys, key))
        row.update(trials=n, event=event, reference_events=int(x.sum()), new_events=int(y.sum()),
                   reference_rate=float(x.mean()), new_rate=float(y.mean()),
                   reference_ci_low=wilson(int(x.sum()), n)[0], reference_ci_high=wilson(int(x.sum()), n)[1],
                   new_ci_low=wilson(int(y.sum()), n)[0], new_ci_high=wilson(int(y.sum()), n)[1],
                   paired_difference=float(diffs.mean()), paired_ci_low=float(np.quantile(boot, .025)),
                   paired_ci_high=float(np.quantile(boot, .975)), reference_only=int(((x == 1) & (y == 0)).sum()),
                   new_only=int(((x == 0) & (y == 1)).sum()))
        result.append(row)
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--recovery', action='store_true', help='compare coherent-adaptive with recovery mode')
    p.add_argument('--trials', type=int, default=2, help='independent draws per cell')
    p.add_argument('--seed', type=int, default=20261231)
    p.add_argument('--jobs', type=int, default=2)
    p.add_argument('--batch-size', type=int, default=150)
    p.add_argument('--work', type=Path, default=ROOT / 'out/janus-campaign')
    args = p.parse_args()
    if not 1 <= args.trials <= 10000 or not 1 <= args.jobs <= 64 or not 1 <= args.batch_size <= 1000 or not 0 <= args.seed < 2**32:
        p.error('invalid trials, jobs, batch size or seed')
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=False)
    cases = []
    for band_i, (band, first, spacing) in enumerate(BANDS):
        for frame_i, name in enumerate(FRAMES):
            for condition_i, condition in enumerate(CONDITIONS):
                for snr_i, snr in enumerate(SNRS):
                    for trial in range(args.trials):
                        # SeedSequence keys are independent of batching and scheduling.
                        seed = int(np.random.SeedSequence([args.seed, band_i, frame_i, condition_i, snr_i, trial]).generate_state(1)[0])
                        cases.append(dict(band=band, first_bin=first, spacing_hz=spacing, frame=name,
                                          condition=condition, snr_db=snr, trial=trial, seed=seed,
                                          onset_samples=300 + seed % 50))
    config = {'trials': args.trials, 'seed': args.seed, 'jobs': args.jobs,
        'batch_size': args.batch_size, 'mode': os.environ.get('MODE', 'release'), 'frames': {k: v.hex() for k, v in FRAMES.items()}}
    if args.recovery:
        config['recovery'] = True
    (work / 'config.json').write_text(json.dumps(config, indent=2) + '\n')
    batches = [cases[i:i+args.batch_size] for i in range(0, len(cases), args.batch_size)]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        chunks = list(pool.map(lambda item: run_batch(item[0], item[1], work, args.recovery), enumerate(batches)))
    rows = list(itertools.chain.from_iterable(chunks))
    write_csv(work / 'trials.csv', rows)
    write_csv(work / 'summary.csv', summarize(rows, args.seed))
    print(f'{len(cases)} paired recordings in {work}')


if __name__ == '__main__':
    main()
