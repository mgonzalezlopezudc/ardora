# SPDX-License-Identifier: LGPL-3.0-or-later
"""Measure the offline AIS calibration filters and exercise the sample receiver."""
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/protocol/ais"))
import generate_gmsk_reference as reference


def measure(bt, samples_per_bit):
    taps = reference.gaussian(bt, samples_per_bit)
    # A two-sided FFT has one positive-frequency bin per 1 / 4096 bit rates.
    response = np.fft.rfft(taps, n=4096 * samples_per_bit)
    power = np.abs(response / response[0]) ** 2
    crossing = int(np.flatnonzero(power <= .5)[0])
    return (crossing - 1) / 4096, crossing / 4096


def check():
    for name, setting, target in (("transmit", reference.TRANSMIT_BT, .4),
                                  ("receive", reference.RECEIVE_BT, .5)):
        for rate in (reference.SAMPLES_PER_BIT, 2 * reference.SAMPLES_PER_BIT):
            low, high = measure(setting, rate)
            # One bin each for the grid and the finite kernel approximation.
            if not target - 2 / 4096 <= low < high <= target + 2 / 4096:
                raise RuntimeError((name, rate, low, high))
            print(name, rate, low, high)
    for index, (payload, ramp) in enumerate(reference.VALIDATION_PAYLOADS):
        # Use the same seed across controls. Noise alone must not acquire.
        seed = 5930 + index
        locked, _ = reference.trials(payload, ramp, 10, 128, seed, noise_only=True)
        clean = reference.trials(payload, ramp, 10, 128, seed)
        weak = reference.trials(payload, ramp, 0, 128, seed)
        if locked or clean != (128, 128) or weak[1] >= clean[1]:
            raise RuntimeError((index, locked, clean, weak))
        print(index, locked, clean, weak)


if __name__ == "__main__":
    check()
