#!/usr/bin/env python3
"""Paired native-stream comparison; see stats.md for definitions and caveats."""
import argparse
import csv
import math
import os
from pathlib import Path
import struct
import subprocess

import numpy as np
from scipy.signal import fftconvolve

from matrix import FRAME, recording

ROOT = Path(__file__).resolve().parents[2]
RATE = 48000
LENGTH = 96000
OFFSET = 24000


def measured_wave(path, wave):
    """Apply imported integer-grid FIR with output-time linear interpolation."""
    times, gains, delays = [], [], None
    with path.open(newline='') as f:
        reader = csv.DictReader(f)
        if reader.fieldnames != ['time_s', 'delay_s', 'gain']:
            raise ValueError(f'Unexpected header: {path}')
        current, ds, gs = None, [], []
        for row in reader:
            t, d, g = (float(row[k]) for k in reader.fieldnames)
            if t != current:
                if current is not None:
                    if delays is None:
                        delays = ds
                    elif ds != delays:
                        raise ValueError('Changing delay grid')
                    gains.append(gs)
                times.append(t)
                current, ds, gs = t, [], []
            ds.append(d)
            gs.append(g)
        if current is None:
            raise ValueError(f'Empty channel: {path}')
        if delays is None:
            delays = ds
        elif ds != delays:
            raise ValueError('Changing delay grid')
        gains.append(gs)
    offsets = np.rint(np.asarray(delays) * RATE).astype(int)
    if not np.allclose(np.asarray(delays) * RATE, offsets, rtol=0, atol=1e-7) or not np.array_equal(offsets, np.arange(len(offsets))):
        raise ValueError('Expected contiguous sample-spaced channel taps')
    times = np.asarray(times)
    if np.any(np.diff(times) <= 0):
        raise ValueError('Channel times must increase')
    # The channel begins at its first snapshot, aligned to the frame's first sample.
    n = len(wave) + len(offsets) - 1
    clock = times[0] + np.arange(n) / RATE
    out = np.zeros(n)
    for i, g in enumerate(gains):
        weights = np.ones(n)
        if i:
            weights *= np.clip((clock - times[i-1]) / (times[i] - times[i-1]), 0, 1)
        if i + 1 < len(times):
            weights *= np.clip((times[i+1] - clock) / (times[i+1] - times[i]), 0, 1)
        if np.any(weights):
            out += weights * fftconvolve(wave, g)[:n]
    return out


def wilson(k, n):
    if not n:
        return ('', '')
    z = 1.959963984540054
    p = k / n
    d = 1 + z*z/n
    center = (p + z*z/(2*n))/d
    half = z*math.sqrt(p*(1-p)/n + z*z/(4*n*n))/d
    return (max(0., center-half), min(1., center+half))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--trials', type=int, default=4, help='independent noise draws per condition (default: 4)')
    p.add_argument('--seed', type=int, default=20261231)
    p.add_argument('--snr', type=float, nargs='+', default=[-12.0, -6.0, 0.0], help='per-sample dB')
    p.add_argument('--channel-dir', type=Path, default=ROOT / 'out/janus-replay')
    p.add_argument('--work', type=Path, default=ROOT / 'out/janus-stats')
    args = p.parse_args()
    if not 1 <= args.trials <= 10000 or not all(math.isfinite(x) and -60 <= x <= 60 for x in args.snr):
        p.error('trials must be 1..10000 and SNR finite within -60..60 dB')
    args.work.mkdir(parents=True, exist_ok=True)
    # matrix.recording produces a clean continuous-phase Band A frame with a
    # short leading/trailing pad; remove the pad to align the channel clock.
    base, onset = recording(59, 160, 'clean', None, 0, 0, 0, 100)
    frame = base[onset:onset + 52800]
    waves = {'synthetic': frame}
    for i in (1, 2):
        path = args.channel_dir / f'native-{i}.csv'
        if not path.is_file():
            raise FileNotFoundError(f'{path}; create the full-window conversions described in sample-channel.md')
        waves[f'blue-{i}'] = measured_wave(path, frame)
    rng = np.random.default_rng(args.seed)
    cases = []
    with (args.work / 'samples.bin').open('wb') as f:
        for channel, wave in waves.items():
            if OFFSET + len(wave) > LENGTH:
                raise ValueError('Channel tail exceeds recording')
            power = np.dot(wave, wave) / len(frame)
            if not np.isfinite(power) or power <= 0:
                raise ValueError(f'Invalid power for {channel}')
            for snr in args.snr:
                sigma = math.sqrt(power * 10**(-snr/10))
                for trial in range(args.trials):
                    samples = rng.normal(0, sigma, LENGTH)
                    samples[OFFSET:OFFSET + len(wave)] += wave
                    f.write(struct.pack('=I', LENGTH))
                    samples.astype('=f8').tofile(f)
                    cases.append((channel, snr, trial, True))
        # Noise-only controls use the synthetic reference power at each SNR.
        for snr in args.snr:
            sigma = math.sqrt(.5 * 10**(-snr/10))
            for trial in range(args.trials):
                f.write(struct.pack('=I', LENGTH))
                rng.normal(0, sigma, LENGTH).astype('=f8').tofile(f)
                cases.append(('noise', snr, trial, False))
    env = dict(os.environ, JANUS_STATS_INPUT=str((args.work / 'samples.bin').resolve()),
               JANUS_STATS_OUTPUT=str((args.work / 'decisions.txt').resolve()))
    env.setdefault('MODE', 'release')
    subprocess.run([str(ROOT / 'tests/run-test'), str(ROOT / 'audit/janus/Stats.test')], env=env, check=True)
    report(args, cases, list(waves))


def report(args, cases, channels):
    lines = (args.work / 'decisions.txt').read_text().splitlines()
    if len(lines) != 2 * len(cases):
        raise ValueError('Unexpected decision count')
    rows = []
    for idx, (channel, snr, trial, offered) in enumerate(cases):
        for mode, line in zip(('legacy', 'advanced'), lines[2*idx:2*idx+2], strict=True):
            fields = line.split()
            triggers, projections, n = map(int, fields[:3])
            if len(fields) != n + 3:
                raise ValueError(f'Invalid decision: {line}')
            packets = [bytes.fromhex(x) if x != '-' else b'' for x in fields[3:]]
            first = packets[0] if packets else b''
            comparable = offered and len(first) == len(FRAME)
            errors = sum((a ^ b).bit_count() for a, b in zip(first, FRAME)) if comparable else 0
            rows.append(dict(channel=channel, snr_db=snr, trial=trial, receiver=mode,
                             triggers=triggers, projections=projections, offered=int(offered), packets=n, correct=int(FRAME in packets),
                             first_packet=first.hex(), bit_errors=errors, bits=8*len(FRAME) if comparable else 0))
    with (args.work / 'trials.csv').open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)
    summary = []
    bootstrap = np.random.default_rng(args.seed ^ 0x5A5A)
    for channel in (*channels, 'noise'):
        for snr in args.snr:
            for mode in ('legacy', 'advanced'):
                group = [r for r in rows if r['channel'] == channel and r['snr_db'] == snr and r['receiver'] == mode]
                n = len(group)
                events = sum(r['packets'] > 0 for r in group)
                correct = sum(r['correct'] for r in group)
                errors = sum(r['bit_errors'] for r in group)
                bits = sum(r['bits'] for r in group)
                # Cluster bootstrap resamples whole trials, not dependent bits.
                ber_samples = []
                for _ in range(2000):
                    indices = bootstrap.integers(0, n, n)
                    b = sum(group[i]['bits'] for i in indices)
                    if b:
                        ber_samples.append(sum(group[i]['bit_errors'] for i in indices) / b)
                lo, hi = np.quantile(ber_samples, [.025, .975]) if ber_samples else ('', '')
                summary.append(dict(channel=channel, snr_db=snr, receiver=mode, trials=n,
                    triggers=sum(r['triggers'] for r in group), projections=sum(r['projections'] for r in group),
                    detected_or_false_alarm=events, probability=events/n, detection_ci_low=wilson(events, n)[0], detection_ci_high=wilson(events, n)[1],
                    per=(n-correct)/n if channel != 'noise' else '',
                    ber=errors/bits if bits else '', packet_errors=n-correct if channel != 'noise' else '',
                    per_ci_low=wilson(n-correct, n)[0] if channel != 'noise' else '',
                    per_ci_high=wilson(n-correct, n)[1] if channel != 'noise' else '',
                    bit_errors=errors, compared_bits=bits, ber_ci_low=lo, ber_ci_high=hi))
    with (args.work / 'summary.csv').open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=summary[0], lineterminator='\n')
        writer.writeheader()
        writer.writerows(summary)
    print(f'{len(cases)} paired recordings; results in {args.work}')


if __name__ == '__main__':
    main()
