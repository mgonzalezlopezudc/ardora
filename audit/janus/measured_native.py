#!/usr/bin/env python3
"""Compare two native JANUS receivers on paired measured-channel replays.

See measured-results.md for the channel, translation and SNR conventions.
The same 72 noisy waveforms are offered to both receivers. This is a small,
selected set of correlated windows, not a field packet-error-rate estimate.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import itertools
import json
import os
from pathlib import Path

import h5py
import numpy as np
from uwa_channels import replay

import dynamic
from campaign import FRAMES, ROOT, write_csv
from channel_check import vectors
from measured_replay import BAND, FILES, FS, STARTS, digest, shifted
from tracking import render

SNRS = (-12, -6, 0)
REPLICATES = 2
SEED = 20270103


def prepare(data):
    frame, bins = next(vectors())
    if frame != FRAMES['baseline']:
        raise ValueError('Frozen waveform does not match the native expected frame')
    x = render(bins)
    if len(x) != 52800:
        raise ValueError('Unexpected frozen v4 waveform length')
    x13 = shifted(x, 1560)
    np.testing.assert_allclose(shifted(x13, -1560), x, atol=.01, rtol=0)
    signals = {}
    for name, (md5, split) in FILES.items():
        path = data / name
        if digest(path) != md5:
            raise ValueError(f'Wrong digest: {path}')
        with h5py.File(path, 'r') as channel:
            fs_delay = float(channel['params/fs_delay'][0, 0])
            if (float(channel['params/fc'][0, 0]) != 13000 or fs_delay != 9765.625
                    or 'phi_hat' not in channel or 'f_resamp' in channel
                    or float(channel['version'][0, 0]) != 1):
                raise ValueError(f'Unexpected measured channel metadata: {path}')
            taps = channel['h_hat']
            total = 0.
            for i in range(0, len(taps), 128):
                part = taps[i:i + 128]
                total += np.sum(part['real'] ** 2 + part['imag'] ** 2)
            np.testing.assert_allclose(total / len(taps), taps.shape[1] / float(channel['meta/nsd'][0, 0]), rtol=1e-5)
            for sec in STARTS:
                y13 = replay(x13, FS, [0], channel, start=round(sec * fs_delay))[:, 0]
                y = shifted(y13, -1560)
                power = np.dot(y, y) / len(x)
                if not np.isfinite(y).all() or not np.isfinite(power) or power <= 0:
                    raise ValueError(f'Invalid replay: {name} {sec}s')
                signals[name, sec] = (np.pad(y, (4800, 4800)), power)
                print(f'{split} {name} {sec}s: {len(y)} samples, power {power:.8g}', flush=True)
    return signals


def make_cases():
    cases = []
    for ri, (name, (_, split)) in enumerate(FILES.items()):
        for wi, sec in enumerate(STARTS):
            for si, snr in enumerate(SNRS):
                for trial in range(REPLICATES):
                    seed = int(np.random.SeedSequence([SEED, ri, wi, si, trial]).generate_state(1)[0])
                    cases.append(dict(band='A', first_bin=59, spacing_hz=160, frame='baseline',
                                      condition='measured', snr_db=snr, trial=trial, seed=seed,
                                      onset_samples=4800, record=name, split=split, start_s=sec))
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, default=ROOT / 'out/janus-replay')
    parser.add_argument('--work', type=Path, default=ROOT / 'out/janus-measured-native')
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--batch-size', type=int, default=12)
    parser.add_argument('--render-only', action='store_true', help='validate replay and noise without native simulation')
    args = parser.parse_args()
    if not 1 <= args.jobs <= 64 or not 1 <= args.batch_size <= 800:
        parser.error('jobs must be 1–64 and batch size 1–800')
    signals = prepare(args.data)
    cases = make_cases()

    def noisy(case):
        y, power = signals[case['record'], case['start_s']]
        sigma = np.sqrt(power * FS / (2 * BAND) * 10 ** (-case['snr_db'] / 10))
        return y + np.random.default_rng(case['seed']).normal(0, sigma, len(y))

    if args.render_only:
        for case in cases:
            y = noisy(case)
            if not np.isfinite(y).all() or not np.array_equal(y, noisy(case)):
                raise ValueError(f'Invalid or non-reproducible waveform: {case}')
        print(f'Validated {len(cases)} deterministic noisy waveforms; no native runs')
        return

    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=False)
    config = dict(seed=SEED, records=FILES, starts_s=STARTS, snr_db=SNRS,
                  replicates=REPLICATES, jobs=args.jobs, batch_size=args.batch_size,
                  frame=FRAMES['baseline'].hex(), mode=os.environ.get('MODE', 'release'),
                  blind=True, signal_power='replayed energy divided by transmitted frame samples',
                  noise_band_hz=BAND, fs_hz=FS, padding_samples=4800)
    (work / 'config.json').write_text(json.dumps(config, indent=2) + '\n')
    os.environ['JANUS_DYNAMIC_BLIND'] = '1'
    batches = [cases[i:i + args.batch_size] for i in range(0, len(cases), args.batch_size)]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        chunks = list(pool.map(lambda item: dynamic.run_batch(*item, work, enhanced=True, render=noisy), enumerate(batches)))
    rows = list(itertools.chain.from_iterable(chunks))
    if len(rows) != 2 * len(cases):
        raise ValueError('Unexpected number of decisions')
    write_csv(work / 'trials.csv', rows)
    summaries = []
    for name, (_, split) in FILES.items():
        for snr in SNRS:
            for receiver in sorted({r['receiver'] for r in rows}):
                group = [r for r in rows if r['record'] == name and r['snr_db'] == snr and r['receiver'] == receiver]
                if len(group) != len(STARTS) * REPLICATES:
                    raise ValueError('Unexpected summary denominator')
                summaries.append(dict(record=name, split=split, snr_db=snr, receiver=receiver,
                                      attempts=len(group), matches=sum(r['outcome'] == 'match' for r in group),
                                      wrong=sum(r['outcome'] == 'wrong' for r in group),
                                      misses=sum(r['outcome'] == 'miss' for r in group)))
    write_csv(work / 'summary.csv', summaries)
    print(f'{len(cases)} paired recordings in {work}')


if __name__ == '__main__':
    main()
