#!/usr/bin/env python3
"""Run paired bounded dynamic-channel JANUS trials; see dynamic.md."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import itertools
import json
import math
import os
from pathlib import Path
import struct
import subprocess

import numpy as np

from campaign import ROOT, FRAMES, summarize, write_csv
from matrix import BANDS
from modem import transmit

CONDITIONS = ('direct', 'smooth', 'sinusoid-echo', 'smooth-echo', 'noise')
SNRS = (-21, -18, -12, -6)
NAMES = ('baseline', 'chat-8')


def recording(first, packet, condition, snr, seed):
    tones = transmit(packet)
    length = len(tones) * 300
    onset = 300 + seed % 50
    # Extra samples allow for frame duration changes and the delayed echo.
    t = np.arange(length + 600, dtype=float)
    u = t / length
    if condition.startswith('smooth'):
        # Integral of a quadratic fractional rate, with mean offset +0.002.
        source = length * (1.002*u + .003*(u*u-u) +
                           .004*((u-.5)**3/3 + 1/24 - u/12))
    elif condition == 'sinusoid-echo':
        source = t + .005 * length / (2*np.pi) * (1-np.cos(2*np.pi*u))
    else:
        source = t
    valid = (source >= 0) & (source < length)
    chip = np.floor(source[valid] / 300).astype(int)
    j = source[valid] - chip * 300
    signal = np.zeros(len(t))
    # Match addJanusSamples' per-chip source-time phase and +1 convention.
    signal[valid] = np.cos(2*np.pi*(first + tones[chip])*(j+1)/300)
    y = np.zeros(onset + len(t) + 900)
    if condition != 'noise':
        y[onset:onset+len(t)] += signal
        if condition.endswith('two-echo'):
            y[onset+105:onset+105+len(t)] += .48 * signal
            y[onset+285:onset+285+len(t)] -= .32 * signal
        elif condition.endswith('echo'):
            y[onset+150:onset+150+len(t)] += .6 * signal
    rng = np.random.default_rng(seed)
    y += rng.normal(0, math.sqrt(.5 * 10**(-snr/10)), len(y))
    return y


def receivers(enhanced, chat=False):
    if chat:
        return ('enhanced', 'chat')
    return ('dynamic', 'enhanced') if enhanced else ('previous', 'dynamic')


def run_batch(batch, cases, work, enhanced=False, render=None, chat=False):
    directory = work / f'batch-{batch:06d}'
    directory.mkdir()
    source, output = directory / 'samples.bin', directory / 'decisions.txt'
    with source.open('wb') as stream:
        for case in cases:
            y = render(case) if render else recording(case['first_bin'], FRAMES[case['frame']], case['condition'], case['snr_db'], case['seed'])
            # Fourth field is reserved by the shared exchange format, never a receiver hint.
            stream.write(struct.pack('=IIII', len(y), case['first_bin'], case['spacing_hz'], 0))
            y.astype('=f8').tofile(stream)
    env = dict(os.environ, JANUS_DYNAMIC_INPUT=str(source), JANUS_DYNAMIC_OUTPUT=str(output))
    env.pop('JANUS_DYNAMIC_CHAT', None)
    if chat:
        env['JANUS_DYNAMIC_CHAT'] = '1'
    env.pop('JANUS_DYNAMIC_ENHANCED', None)
    if enhanced:
        env['JANUS_DYNAMIC_ENHANCED'] = '1'
    if render is None:
        env.pop('JANUS_DYNAMIC_BLIND', None)
    env.setdefault('MODE', 'release')
    with (directory / 'run.log').open('w') as log:
        subprocess.run([str(ROOT / 'tests/run-test'), str(ROOT / 'audit/janus/Dynamic.test')],
                       env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    lines = output.read_text().splitlines()
    if len(lines) != 2 * len(cases):
        raise ValueError(f'{directory}: expected {2 * len(cases)} decisions, got {len(lines)}')
    rows = []
    for case, pair in zip(cases, zip(lines[::2], lines[1::2]), strict=True):
        for receiver, line in zip(receivers(enhanced, chat), pair, strict=True):
            fields = line.split()
            if len(fields) != 4:
                raise ValueError(f'{directory}: invalid decision {line!r}')
            decoded = b'' if fields[0] == '-' else bytes.fromhex(fields[0])
            expected = b'' if case['condition'] == 'noise' else FRAMES[case['frame']]
            outcome = (('false-alarm' if decoded else 'reject') if not expected else
                       ('match' if decoded == expected else 'wrong' if decoded else 'miss'))
            rows.append({**case, 'receiver': receiver, 'expected_hex': expected.hex(), 'decoded_hex': decoded.hex(),
                         'outcome': outcome, 'estimated_onset': float(fields[1]),
                         'estimated_scale': float(fields[2]), 'hits': int(fields[3])})
    source.unlink()
    return rows


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--chat', action='store_true', help='compare enhanced receiver with and without v4 chat recovery')
    p.add_argument('--enhanced', action='store_true', help='compare dynamic and multi-echo receivers')
    p.add_argument('--trials', type=int, default=2)
    p.add_argument('--seed', type=int, default=20270103)
    p.add_argument('--jobs', type=int, default=2)
    p.add_argument('--batch-size', type=int, default=100)
    p.add_argument('--work', type=Path, default=ROOT / 'out/janus-dynamic')
    args = p.parse_args()
    if not 1 <= args.trials <= 4 or not 1 <= args.jobs <= 64 or not 1 <= args.batch_size <= 800 or not 0 <= args.seed < 2**32:
        p.error('invalid trials (1–4), jobs (1–64), batch size (1–800) or seed')
    if args.chat and args.enhanced:
        p.error('select a single comparison')
    names = ('chat-1', 'chat-8', 'chat-24') if args.chat else NAMES
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=False)
    cases = []
    for bi, (band, first, spacing) in enumerate(BANDS):
        for fi, name in enumerate(names):
            conditions = ('direct', 'two-echo', 'smooth-two-echo', 'noise') if args.enhanced or args.chat else CONDITIONS
            for ci, condition in enumerate(conditions):
                for si, snr in enumerate(SNRS):
                    for trial in range(args.trials):
                        seed = int(np.random.SeedSequence([args.seed, bi, fi, ci, si, trial]).generate_state(1)[0])
                        cases.append(dict(band=band, first_bin=first, spacing_hz=spacing, frame=name,
                                          condition=condition, snr_db=snr, trial=trial, seed=seed,
                                          onset_samples=300 + seed % 50))
    config = dict(chat=args.chat, enhanced=args.enhanced, trials=args.trials, seed=args.seed, jobs=args.jobs, batch_size=args.batch_size,
                  mode=os.environ.get('MODE', 'release'), frames={k: FRAMES[k].hex() for k in names})
    (work / 'config.json').write_text(json.dumps(config, indent=2) + '\n')
    batches = [cases[i:i+args.batch_size] for i in range(0, len(cases), args.batch_size)]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        chunks = list(pool.map(lambda item: run_batch(*item, work, enhanced=args.enhanced, chat=args.chat), enumerate(batches)))
    rows = list(itertools.chain.from_iterable(chunks))
    write_csv(work / 'trials.csv', rows)
    summaries = summarize(rows, args.seed)
    keys = ('band', 'frame', 'condition', 'snr_db')
    groups = itertools.groupby(rows, key=lambda row: tuple(row[k] for k in keys))
    for summary, (_, group) in zip(summaries, groups, strict=True):
        observations = list(group)
        for receiver in receivers(args.enhanced, args.chat):
            for outcome in ('match', 'wrong', 'miss', 'false-alarm', 'reject'):
                summary[f'{receiver}_{outcome.replace("-", "_")}'] = sum(
                    row['receiver'] == receiver and row['outcome'] == outcome for row in observations)
    write_csv(work / 'summary.csv', summaries)
    print(f'{len(cases)} paired recordings in {work}')


if __name__ == '__main__':
    main()
