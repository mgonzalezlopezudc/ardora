# SPDX-License-Identifier: LGPL-3.0-or-later
"""Extract bounded, normalized UWA channel estimates; see README for license and limits."""
import argparse
import hashlib
from pathlib import Path
import h5py
import numpy as np

INPUTS = {
    'red_2': ('0e42027cd51137e0c4519c7a9c109568ab513a5eece1abfc60b0073fe605f6eb', 19200.),
    'blue_1': ('11dc8eae246f44782fe1a4909af380d8f4da642f802fdcb17e083c63d0be07d1', 9765.625),
}
def extract(path, output, rate):
    with h5py.File(path) as f, output.open('w') as out:
        if float(f['params/fs_delay'][0, 0]) != rate or 'f_resamp' in f:
            raise ValueError('unexpected sample convention')
        n = round(rate * .01)
        fs_time = float(f['params/fs_time'][0, 0])
        for k in range(100):
            i = round(k * .1 * rate)
            phases = f['phi_hat'][i:i + 2*n + 1, 0]
            h = f['h_hat'][int(k * .1 * fs_time), 0]
            energy = h['real']**2 + h['imag']**2
            if len(phases) != 2*n+1 or not np.isfinite(phases).all() or not np.isfinite(energy).all() or energy.sum() <= 0:
                raise ValueError('invalid data')
            # Keep the 16 strongest delay bins within 9 ms of the strongest bin.
            peak = int(np.argmax(energy))
            candidates = np.arange(max(0, peak-int(.009*rate)), min(len(energy), peak+int(.009*rate)+1))
            strongest = candidates[np.argsort(energy[candidates])[-16:]]
            strongest.sort()
            if (strongest[-1]-strongest[0])/rate >= .01:
                strongest = strongest[strongest <= strongest[0] + int(.009*rate)]
            powers = energy[strongest] / energy.sum()
            values = [str(n), str(len(strongest)), *(format(float(x), '.17g') for x in phases)]
            for tap, power in zip(strongest, powers):
                values.extend((format((int(tap)-int(strongest[0]))/rate, '.17g'), format(float(power), '.17g')))
            out.write(' '.join(values) + '\n')

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('data', type=Path); p.add_argument('output', type=Path)
    a = p.parse_args(); a.output.mkdir(parents=True, exist_ok=True)
    for name, (digest, rate) in INPUTS.items():
        path = a.data / (name+'.mat')
        with path.open('rb') as f:
            if hashlib.file_digest(f, 'sha256').hexdigest() != digest:
                raise ValueError('source digest mismatch: '+str(path))
        extract(path, a.output / (name+'.trace'), rate)
