# SPDX-License-Identifier: LGPL-3.0-or-later
"""Frozen 5 ms phase predictor on fresh UWA channel records; not a modem decoder."""
import argparse
import hashlib
from pathlib import Path
import numpy as np

FILES = {
    'red_2.mat': ('0e42027cd51137e0c4519c7a9c109568ab513a5eece1abfc60b0073fe605f6eb', 25000, 19200, 96),
    'blue_1.mat': ('11dc8eae246f44782fe1a4909af380d8f4da642f802fdcb17e083c63d0be07d1', 13000, 9765.625, 49),
}


def evaluate_phase(phase, n):
    if n < 2 or len(phase) < 2*n+1 or not np.isfinite(phase).all():
        raise ValueError('invalid or truncated phase')
    count = (len(phase)-1)//n
    phase = phase[:count*n+1]
    step = np.diff(phase[::n])[:-1] / n
    current = phase[:-1].reshape(count, n)[1:]
    predicted = (np.sinc(n*step/(2*np.pi))/np.sinc(step/(2*np.pi)))**2
    actual = abs(np.exp(1j*current).mean(axis=1))**2
    corrected = abs(np.exp(1j*(current-step[:,None]*np.arange(n))).mean(axis=1))**2
    return predicted, actual, corrected


def controls():
    n = 96
    phase = 2*np.pi*100*np.arange(4*n+1)/19200
    p, a, c = evaluate_phase(phase, n)
    np.testing.assert_allclose(p, a, atol=1e-12, rtol=0)
    np.testing.assert_allclose(c, 1, atol=1e-12, rtol=0)
    # A surprise change from zero to one full cycle in one interval must fail.
    step = 2*np.pi*np.maximum(0, np.arange(4*n+1)-n)/n
    p, a, c = evaluate_phase(step, n)
    assert abs(p[0]-a[0]) > .01 and c[0] < .99 and c[1] > .99
    for bad in (np.array([0., np.nan, 1.]), np.zeros(2*n)):
        try: evaluate_phase(bad, n)
        except ValueError: pass
        else: raise AssertionError('invalid phase accepted')
    print('Synthetic positive and negative controls passed')


def measured(path, digest, carrier, rate, n):
    import h5py
    with path.open('rb') as stream:
        if hashlib.file_digest(stream, 'sha256').hexdigest() != digest:
            raise ValueError('input digest mismatch: '+str(path))
    with h5py.File(path) as f:
        if ('f_resamp' in f or f['version'][0,0] != 1 or f['params/fc'][0,0] != carrier or
                f['params/fs_delay'][0,0] != rate):
            raise ValueError('unexpected channel metadata')
        taps = f['h_hat']
        energy = 0.
        for start in range(0, len(taps), 128):
            v = taps[start:start+128]
            energy += np.sum(v['real']**2 + v['imag']**2)
        energy /= len(taps)
        np.testing.assert_allclose(energy, taps.shape[1]/f['meta/nsd'][0,0], rtol=1e-5, atol=0)
        phase = f['phi_hat'][:,0]
    p, a, c = evaluate_phase(phase, n)
    bad = (abs(p-a) > .01) | (c < .99)
    print(f'{path.name}: window={1000*n/rate:.8f} ms, energy={energy:.8g}, '
          f'uncorrected_min={a.min():.8g}, error_max={max(abs(p-a)):.8g}, '
          f'corrected_min={c.min():.8g}, failures={bad.sum()}/{len(bad)}')
    return not bad.any()


def main():
    if not __debug__:
        raise SystemExit("Run this checker without Python optimization so that all assertions execute.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, help='directory with pinned red_2.mat and blue_1.mat')
    args = parser.parse_args()
    controls()
    if args.data:
        passed = [measured(args.data/name, *params) for name, params in FILES.items()]
        if not all(passed):
            raise SystemExit('Fresh-record phase gate failed')

if __name__ == '__main__':
    main()
