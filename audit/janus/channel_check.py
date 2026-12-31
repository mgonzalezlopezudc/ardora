"""Decode frozen Band A symbols under reproducible time-varying conditions."""
from pathlib import Path
import re

import numpy as np

from waveform import CHIP, RATE, receive

VECTORS = Path(__file__).resolve().parents[2] / "tests/unit/JanusExternalVectors.h"
ONSET = 1739


def vectors(limit=3):
    # Keep transmitter inputs independent of the demodulator's hop generator.
    strings = re.findall(r'\{\s*((?:"[0-9a-f]+"\s*)+),\s*((?:"[A-Z]+"\s*)+),\s*\}', VECTORS.read_text())
    for data, tones in strings[:limit]:
        frame = bytes.fromhex("".join(re.findall(r'"(.*?)"', data)))
        bins = [ord(c) - ord("A") for c in tones if c.isupper()]
        yield frame, np.array(bins)


def channel(bins, impaired, noise):
    # Band A has 26 slots of 160 Hz, with 300 samples per chip at 48 kHz.
    tones = np.repeat(9440 + 160 * bins, CHIP)
    drift = np.linspace(-12, 12, len(tones)) if impaired else 0
    direct = np.cos(2 * np.pi * np.cumsum(tones + drift) / RATE)
    samples = np.pad(direct, (ONSET, 500))
    if impaired:
        # A second path arrives half a chip later at 25% of direct amplitude.
        samples[150:] += .25 * samples[:-150].copy()
    level = np.full(len(samples), .12)
    if impaired:
        level[ONSET + 32 * CHIP:] = .42
    return samples + noise * level


def check():
    rng = np.random.default_rng(9174)
    cases = list(vectors())
    if [len(frame) for frame, _ in cases] != [8, 8, 12]:
        raise RuntimeError("Missing or reordered external vectors")
    for frame, bins in cases:
        noise = rng.standard_normal(ONSET + len(bins) * CHIP + 500)
        for impaired in (False, True):
            samples = channel(bins, impaired, noise)
            observed, start, shift = receive(samples, len(frame))
            if observed != frame or abs(start - ONSET) > 10:
                raise RuntimeError((frame.hex(), observed.hex(), start))
            print(frame.hex(), "varying" if impaired else "control", start, round(shift, 2))
    # Keep the preamble and header intact. Remove all cargo samples.
    try:
        receive(samples[:ONSET + 176 * CHIP], len(frame))
    except ValueError as error:
        if str(error) != "Truncated data":
            raise
    else:
        raise RuntimeError("Accepted a frame with missing cargo")


if __name__ == "__main__":
    check()
