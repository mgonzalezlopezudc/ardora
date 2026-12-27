# SPDX-License-Identifier: LGPL-3.0-or-later
"""Test common phase prediction over adjacent 10 ms windows (audit/ocean/modems.md)."""
import argparse
import hashlib
from pathlib import Path

import numpy as np


FILES = {
    "black.mat": ("597c2336a6e0352d665c052724a1d5dae3145c8ba82786e1882fb0bcc0deefd5", 18000, 25000),
    "red_1.mat": ("09556b49e453a351f72b5c71435aab0048f68a80ab3b926ca4353dab47e89c45", 25000, 19200),
}


def power(phase):
    return abs(np.exp(1j * phase).mean(axis=-1)) ** 2


def predict(phase, rate):
    """Use only the previous window endpoints to forecast the current phase ramp."""
    if rate % 100 or phase.shape != (rate + 1,) or not np.isfinite(phase).all():
        raise ValueError("Expected one second of finite phase including the final endpoint")
    size = rate // 100
    step = np.diff(phase[::size])[:-1] / size
    # Finite geometric sum for a sampled unit carrier with constant phase increment.
    cycles = step / (2 * np.pi)
    predicted = (np.sinc(size * cycles) / np.sinc(cycles)) ** 2
    current = phase[:-1].reshape(100, size)[1:]
    measured = power(current)
    corrected = power(current - step[:, None] * np.arange(size))
    return cycles * rate, predicted, measured, corrected


def controls():
    rate = 25000
    time = np.arange(rate + 1) / rate
    # A moving source emits 12000 cycles in 1 s. The first and last
    # wavefront travel different ranges to a stationary receiver.
    for closing, duration in [(3, .998), (0, 1.), (-3, 1.002)]:
        arrival = time + (150 - closing * time) / 1500
        phase = 2 * np.pi * 12000 * (time - arrival + arrival[0])
        hz, *_ = predict(phase, rate)
        np.testing.assert_allclose(arrival[-1] - arrival[0], duration, rtol=0, atol=1e-14)
        # Convert the phase slope on transmit time to the receive clock.
        np.testing.assert_allclose(hz / duration, 12000 / duration - 12000, rtol=0, atol=1e-8)
    for offset in (-100, -25, 0, 25, 100):
        hz, predicted, observed, corrected = predict(2 * np.pi * offset * time, rate)
        np.testing.assert_allclose(hz, offset, rtol=0, atol=1e-10)
        np.testing.assert_allclose(predicted, observed, rtol=0, atol=1e-12)
        np.testing.assert_allclose(corrected, 1, rtol=0, atol=1e-12)
    # A sudden one-cycle slip must fail the next prediction, then recover.
    _, predicted, observed, corrected = predict(2 * np.pi * 100 * np.maximum(0, time - .01), rate)
    if predicted[0] != 1 or observed[0] > 1e-12 or corrected[0] > 1e-12 or corrected[1] < .99:
        raise ValueError("Missed the frequency step or failed to recover")
    print("Synthetic carrier controls passed")


def evaluate(path, digest, carrier, rate):
    import h5py

    with path.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != digest:
            raise ValueError(f"{path} differs from the pinned v1.0 file")
    with h5py.File(path) as data:
        if ("f_resamp" in data or data["version"][0, 0] != 1 or
                data["params/fc"][0, 0] != carrier or data["params/fs_delay"][0, 0] != rate):
            raise ValueError("Unexpected tracking metadata")
        # h5py reverses MATLAB axes. Sum tap energy over every receiver and delay.
        taps = data["h_hat"]
        total = 0.
        for start in range(0, len(taps), 128):
            chunk = taps[start:start + 128]
            total += np.sum(chunk["real"] ** 2 + chunk["imag"] ** 2)
        energy = total / len(taps)
        np.testing.assert_allclose(energy, taps.shape[1] / data["meta/nsd"][0, 0], rtol=1e-5, atol=0)
        phase = data["phi_hat"][:, 0]
        hz, predicted, observed, corrected = predict(phase[:rate + 1], rate)

    error = abs(predicted - observed)
    failures = (error > .01) | (corrected < .99)
    print(f"{path.name} energy={energy:.9g} offset_Hz=[{hz.min():.6g},{hz.max():.6g}] "
          f"uncorrected_min={observed.min():.9g} max_error={error.max():.9g} "
          f"corrected_min={corrected.min():.9g} failed={failures.sum()}/{len(error)}")
    # Exploratory check on later complete seconds. Keep the primary gate fixed.
    later = [predict(phase[start:start + rate + 1], rate)
             for start in range(rate, len(phase) - rate, rate)]
    _, forecast, actual, residual = np.concatenate(later, axis=1)
    missed = (abs(forecast - actual) > .01) | (residual < .99)
    print(f"later seconds uncorrected_min={actual.min():.9g} corrected_min={residual.min():.9g} "
          f"max_error={abs(forecast - actual).max():.9g} failed={missed.sum()}/{len(missed)}")
    return not failures.any()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data", type=Path, help="directory with the two original Zenodo MAT files")
    args = parser.parse_args()
    controls()
    if args.data:
        results = [evaluate(args.data / name, *params) for name, params in FILES.items()]
        if not all(results):
            raise SystemExit("Common offset prediction failed the field acceptance limits")
