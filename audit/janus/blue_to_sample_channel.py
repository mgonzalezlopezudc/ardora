#!/usr/bin/env python3
"""Convert a Blue channel window to a causal real passband FIR snapshot CSV."""
import argparse
import csv
from fractions import Fraction

import h5py
import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator
from scipy.signal import resample_poly


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('input')
    p.add_argument('output')
    p.add_argument('--start', type=float, default=0)
    p.add_argument('--duration', type=float, default=.1)
    p.add_argument('--snapshots-per-second', type=float, default=100)
    p.add_argument('--receiver', type=int, default=0, help='zero-based hydrophone index')
    p.add_argument('--sample-rate', type=int, default=48000)
    p.add_argument('--carrier', type=float, default=11440, help='target passband center in Hz')
    args = p.parse_args()
    if (not all(np.isfinite(x) for x in (args.start, args.duration, args.snapshots_per_second, args.carrier))
            or args.start < 0 or args.duration <= 0 or args.snapshots_per_second <= 0
            or args.sample_rate <= 0 or not 0 < args.carrier < args.sample_rate / 2):
        p.error('invalid time, rate or carrier')
    with h5py.File(args.input, 'r') as f:
        fsd = float(f['params/fs_delay'][0, 0])
        fst = float(f['params/fs_time'][0, 0])
        fc = float(f['params/fc'][0, 0])
        if 'phi_hat' not in f or 'f_resamp' in f or float(f['version'][0, 0]) != 1:
            raise ValueError('Expected Blue v1 channel with delay tracking')
        h = f['h_hat'][:, args.receiver, :]
        h = h['real'] + 1j * h['imag']
        phi = np.asarray(f['phi_hat'][:, args.receiver])
        if not np.all(np.isfinite(h)) or not np.all(np.isfinite(phi)):
            raise ValueError('Nonfinite channel estimates')
        tphi = np.arange(len(phi)) / fsd
        arrival = tphi - phi / (2 * np.pi * fc)
        if np.any(np.diff(arrival) <= 0):
            raise ValueError('Tracked arrival times are not strictly increasing')
        end = args.start + args.duration
        if end > min(arrival[-1], (len(h)-1)/fst):
            raise ValueError('Requested window extends past the measured record')
        # A fixed delay makes all the tracked advances causal. Extra padding
        # supplies the resampling filter and cubic interpolation at both ends.
        guard = 32
        advance = int(np.ceil(max(0, np.max(phi)) * fsd / (2*np.pi*fc)))
        left = advance + guard
        right = int(np.ceil(max(0, -np.min(phi)) * fsd / (2*np.pi*fc))) + guard
        delays = (np.arange(h.shape[1] + left + right) - left) / fsd
        phase_at_arrival = PchipInterpolator(arrival, phi, extrapolate=False)
        ratio = Fraction(args.sample_rate / fsd).limit_denominator(100000)
        count = int(np.ceil(args.duration * args.snapshots_per_second))
        times = args.start + np.arange(count + 1) * args.duration / count
        with open(args.output, 'w', newline='') as out:
            w = csv.writer(out, lineterminator='\n')
            w.writerow(('time_s', 'delay_s', 'gain'))
            for t in times:
                phase = float(phase_at_arrival(np.clip(t, arrival[0], arrival[-1])))
                drift = phase / (2*np.pi*fc)
                source_time = np.clip(t + drift, 0, (len(h)-1)/fst)
                pos = source_time * fst
                i = min(int(pos), len(h)-2)
                taps = h[i] + (pos-i) * (h[i+1]-h[i])
                taps = np.pad(taps, (left, right))
                shifted = CubicSpline(delays, taps, extrapolate=False)(delays + drift)
                shifted = np.nan_to_num(shifted) * np.exp(1j*phase)
                resampled = resample_poly(shifted, ratio.numerator, ratio.denominator)
                physical_delay = np.arange(len(resampled)) / args.sample_rate - left/fsd
                real_fir = 2 * fsd / args.sample_rate * np.real(resampled * np.exp(2j*np.pi*args.carrier*physical_delay))
                for k, gain in enumerate(real_fir):
                    w.writerow((format(t, '.17g'), format(k/args.sample_rate, '.17g'), format(gain, '.17g')))
        print(f'{len(times)} snapshots, {len(real_fir)} taps, added delay {left/fsd:.9g} s')


if __name__ == '__main__':
    main()
