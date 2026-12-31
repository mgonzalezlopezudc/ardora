#!/usr/bin/env python3
"""Offline JANUS experiments through measured channel estimates; see measured-results.md."""
import argparse
import csv
import hashlib
from pathlib import Path

import h5py
import numpy as np
from scipy import optimize, signal
from uwa_channels import replay
from channel_check import vectors
from tracking import receive, render

FS = 48000
BAND = 4160
LEVELS = (-18, -15, -12, -9, -6, -3, 0)
STARTS = (0, 3, 6, 9, 12, 15)
REPLICATES = 5
FILES = {
    'blue_1.mat': ('6776481ad636e40b1d6038fa37121fb7', 'fit'),
    'blue_2.mat': ('60cc9bf8a5e9e64b75b5fcaf6b196993', 'holdout'),
}


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'md5').hexdigest()


def probability(beta, x):
    return 1 / (1 + np.exp(-np.clip(beta[0] + beta[1] * x, -30, 30)))


def fit(rows):
    x = np.array([r['snr_db'] for r in rows], dtype=float)
    y = np.array([r['errors'] for r in rows], dtype=float)
    n = np.array([r['attempts'] for r in rows], dtype=float)
    # Tiny fixed ridge makes complete separation a finite estimate.
    def loss(b):
        z = b[0] + b[1] * x
        return np.sum(n * np.logaddexp(0, z) - y * z) + .01 * np.dot(b, b)
    result = optimize.minimize(loss, [0., -.5], method='BFGS', tol=1e-8)
    if not np.isfinite(result.fun):
        raise ValueError('Nonfinite fit')
    return result.x


def shifted(x, hz):
    return np.real(signal.hilbert(x) * np.exp(2j * np.pi * hz * np.arange(len(x)) / FS))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    frame, bins = next(vectors())
    x = render(bins)
    if len(frame) != 8 or len(x) != 52800:
        raise ValueError('Unexpected frozen v4 waveform')
    # Translate center 11.44 kHz to the 13 kHz probe center. This assumes
    # the measured baseband response transfers to Band A; it is not measured there.
    x13 = shifted(x, 1560)
    control = shifted(x13, -1560)
    np.testing.assert_allclose(control, x, atol=.01, rtol=0)
    decoded = receive(np.pad(control, (4800, 4800)))
    if decoded is None or decoded.frame != frame:
        raise ValueError('Clean translated-waveform control failed')
    rng = np.random.default_rng(20261231)
    rows = []
    for name, (md5, split) in FILES.items():
        path = args.data / name
        if digest(path) != md5:
            raise ValueError(f'Wrong digest: {path}')
        with h5py.File(path, 'r') as channel:
            fs_delay = float(channel['params/fs_delay'][0, 0])
            if float(channel['params/fc'][0, 0]) != 13000 or fs_delay != 9765.625 or 'phi_hat' not in channel or 'f_resamp' in channel:
                raise ValueError('Unexpected measured channel metadata')
            if float(channel['version'][0, 0]) != 1:
                raise ValueError('Unexpected channel format')
            taps = channel['h_hat']
            total = 0.
            for i in range(0, len(taps), 128):
                part = taps[i:i + 128]
                total += np.sum(part['real'] ** 2 + part['imag'] ** 2)
            np.testing.assert_allclose(total / len(taps), taps.shape[1] / float(channel['meta/nsd'][0, 0]), rtol=1e-5)
            for sec in STARTS:
                y13 = replay(x13, FS, [0], channel, start=round(sec * fs_delay))[:, 0]
                y = shifted(y13, -1560)
                # Energy / transmitted frame duration, including delayed-path energy.
                power = np.dot(y, y) / len(x)
                if not np.isfinite(power) or power <= 0:
                    raise ValueError('Invalid replay power')
                y = np.pad(y, (4800, 4800))
                for snr in LEVELS:
                    # White real passband noise has B/(fs/2) of its variance
                    # in a B-Hz positive-frequency band.
                    sigma = np.sqrt(power * FS / (2 * BAND) * 10 ** (-snr / 10))
                    errors = 0
                    for _ in range(REPLICATES):
                        decoded = receive(y + rng.normal(0, sigma, len(y)))
                        errors += decoded is None or decoded.frame != frame
                    rows.append(dict(split=split, record=name, start_s=sec, snr_db=snr,
                                     attempts=REPLICATES, errors=errors))
                print(f'{split} {name} {sec}s complete', flush=True)
    beta = fit([r for r in rows if r['split'] == 'fit'])
    for r in rows:
        r['predicted_per'] = f"{probability(beta, r['snr_db']):.8f}"
    with args.output.open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)
    print('logistic error coefficients:', *beta)
    for split in ('fit', 'holdout'):
        for snr in LEVELS:
            group = [r for r in rows if r['split'] == split and r['snr_db'] == snr]
            print(split, snr, sum(r['errors'] for r in group), '/', sum(r['attempts'] for r in group),
                  'prediction', f'{probability(beta, snr):.3f}')


if __name__ == '__main__':
    main()
