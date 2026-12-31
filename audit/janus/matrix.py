"""Run deterministic synthetic recordings through the installed native receiver."""
import argparse
import csv
import os
from pathlib import Path
import struct
import subprocess

import numpy as np

from modem import transmit

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / 'out/janus-matrix'
BANDS = [('A', 59, 160), ('B', 62, 80), ('C', 84, 100),
         ('D', 75, 160), ('E', 99, 250)]
FRAME = bytes.fromhex('4201020000000011')
# SNR is signal mean-square power (1/2 for unit amplitude) / noise variance.
CASES = [('clean', None, 0, 0, 0), ('snr-minus-21', -21, 0, 0, 0),
         ('snr-minus-18', -18, 0, 0, 0), ('snr-minus-12', -12, 0, 0, 0),
         ('snr-minus-6', -6, 0, 0, 0), ('snr-0', 0, 0, 0, 0),
         ('snr-6', 6, 0, 0, 0), ('mobility', 6, .005, 0, 0),
         ('multipath', 6, 0, .6, 0), ('interference', 6, 0, 0, 1),
         ('idle', 6, 0, 0, 0), ('pilot-only', 6, 0, 0, 0)]


def recording(first, spacing, name, snr, variation, echo, interference, seed):
    bins = transmit(FRAME)
    n = len(bins) * 300
    t = np.arange(n, dtype=float)
    # The source time integrates one sinusoidal cycle of fractional rate variation.
    source = t + variation * n / (2 * np.pi) * (1 - np.cos(2 * np.pi * t / n))
    chip = np.minimum((source / 300).astype(int), len(bins) - 1)
    # Independent rectangular continuous-phase oscillator at each sample.
    increments = (2 * np.pi * (first + bins[chip]) / 300 *
                  (1 + variation * np.sin(2 * np.pi * t / n)))
    signal = np.cos(np.cumsum(increments))
    if name in ('idle', 'pilot-only'):
        signal[0 if name == 'idle' else 32 * 300:] = 0
    onset = 300 + seed % 50
    y = np.pad(signal, (onset, 900))
    if echo:
        y[onset + 150:onset + 150 + n] += echo * signal
    rng = np.random.default_rng(seed)
    if snr is not None:
        y += rng.normal(0, np.sqrt(.5 / 10**(snr / 10)), len(y))
    if interference:
        # Equal peak amplitude continuous tone at the middle grid frequency.
        y += interference * np.cos(2 * np.pi * (first + 13) * np.arange(len(y)) / 300)
    return y, onset


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--adaptive', action='store_true', help='use adaptive three-peak staged acquisition')
    modes.add_argument('--coherent', action='store_true', help='use adaptive stream acquisition with coherent processing and pilot validation')
    args = parser.parse_args()
    mode = 'coherent' if args.coherent else 'adaptive' if args.adaptive else 'reference'
    work = WORK / mode if mode != 'reference' else WORK
    work.mkdir(parents=True, exist_ok=True)
    source, output = work / 'samples.bin', work / 'decisions.txt'
    cases = []
    with source.open('wb') as stream:
        for band, first, spacing in BANDS:
            for name, snr, variation, echo, interference in CASES:
                for seed in range(100, 104):
                    samples, onset = recording(first, spacing, name, snr, variation, echo, interference, seed)
                    stream.write(struct.pack('=III', len(samples), first, spacing))
                    samples.astype('=f8').tofile(stream)
                    cases.append((band, first, spacing, name, seed, onset))
    env = dict(os.environ, MODE='release', JANUS_MATRIX_INPUT=str(source), JANUS_MATRIX_OUTPUT=str(output))
    env.pop('JANUS_MATRIX_ADAPTIVE', None)
    env.pop('JANUS_MATRIX_COHERENT', None)
    if mode == 'adaptive':
        env['JANUS_MATRIX_ADAPTIVE'] = '1'
    elif mode == 'coherent':
        env['JANUS_MATRIX_COHERENT'] = '1'
    subprocess.run([ROOT / 'tests/run-test', ROOT / 'audit/janus/Matrix.test'], check=True, env=env)
    write_decisions(cases, output.read_text().splitlines(), mode)


def write_decisions(cases, lines, mode):
    """Validate all decisions before publishing the comparison."""

    if len(lines) != len(cases):
        raise RuntimeError(f'Expected {len(cases)} decisions, received {len(lines)}')
    path = Path(__file__).with_name({'reference': 'matrix-results.csv',
                                    'adaptive': 'matrix-adaptive.csv',
                                    'coherent': 'matrix-coherent.csv'}[mode])
    temporary = path.with_suffix('.csv.tmp')
    with temporary.open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['band', 'first_bin', 'spacing_hz', 'condition', 'seed', 'onset_samples',
                         'outcome', 'estimated_onset_samples', 'estimated_scale', 'preamble_hits',
                         'autonomous_outcome', 'triggers', 'rejected'])
        for case, line in zip(cases, lines, strict=True):
            fields = line.split()
            if len(fields) != 7 or any(fields[i] not in ('match', 'miss', 'wrong') for i in (0, 4)):
                raise ValueError(line)
            if case[3] in ('idle', 'pilot-only'):
                for i in (0, 4):
                    fields[i] = 'reject' if fields[i] == 'miss' else 'false-alarm'
                if fields[0] != 'reject' or fields[4] != 'reject':
                    raise RuntimeError(f'Negative control delivered a packet: {case}, {line}')
            writer.writerow([*case, *fields])
            if case[3] == 'clean' and (fields[0] != 'match' or fields[4] != 'match'):
                raise RuntimeError(f'Clean control failed: {case}, {line}')
    temporary.replace(path)
    print(f'{len(cases)} native decisions written to {path}')


if __name__ == '__main__':
    main()
