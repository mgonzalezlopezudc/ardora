"""Reproduce the Band A monitor controls and paired synthetic trials."""
import argparse
import csv
import sys
from pathlib import Path

import numpy as np
from scipy.interpolate import CubicSpline

from channel_check import vectors
from modem import code, crc, transmit
from tracking import receive
from waveform import CHIP, RATE, read_wav, render, write_wav


def controls(directory):
    cases = list(vectors(None))
    if [len(f) for f, _ in cases] != [8, 8, 12, 40, 108, 488]:
        raise RuntimeError("Unexpected frozen vectors")
    directory.mkdir(parents=True, exist_ok=True)
    for i, (frame, bins) in enumerate(cases):
        path = directory / f"vector-{i}.wav"
        onset = 5 * RATE + 913 if i == 0 else 2131 + i * 139
        write_wav(path, np.pad(render(bins), (onset, 500)))
        result = receive(read_wav(path))
        if not result or result.frame != frame or abs(result.start - onset) > 10:
            raise RuntimeError(path)
    frame, bins = cases[2]
    clean = render(bins)
    bad = bins.copy()
    # Re-encode incorrect CRCs so the convolutional decoder cannot repair them.
    bad[176:] = (bad[176:] & ~1) + code(frame[8:-1] + bytes([frame[-1] ^ 1]))
    header = bins.copy()
    header[32:176] = (header[32:176] & ~1) + code(frame[:7] + bytes([frame[7] ^ 1]))
    negative = [np.zeros_like(clean), np.random.default_rng(42).standard_normal(len(clean)),
                clean[:171*CHIP], clean[:176*CHIP], clean[:-CHIP], render(bad), render(header)]
    for payload in (b'\0\0', b'\0A', b'\x80A'):
        negative.append(render(transmit(frame[:8] + payload + crc(payload, 0x18005))))
    for i, samples in enumerate(negative):
        if receive(samples) is not None:
            raise RuntimeError(f"Accepted negative control {i}")
    print(f"{len(cases)} WAVs matched, {len(negative)} controls rejected", file=sys.stderr)


def channels(x):
    yield "stationary", x, .22
    t = np.arange(len(x))
    spline = CubicSpline(t, x)
    for delta in (.005, .008, .010):
        # Integrate the instantaneous frequency scale to obtain source time.
        offset = delta * len(x) / (2*np.pi) * (1 - np.cos(2*np.pi*t/len(x)))
        yield f"warp-{delta:.3f}", spline(t + offset), .22
    for spacing, gains in [(120, (.99, .98, .94, .89, .88)), (150, (.97, .94, .91, .88, .85))]:
        y = np.pad(x, (0, 1000))
        for i, gain in enumerate(gains, 1):
            lag = spacing * i
            y[lag:lag+len(x)] += gain * x
        yield f"echo-{spacing}", y, .55


def trials():
    frame, bins = list(vectors())[2]
    x = render(bins)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["channel", "seed", "onset", "receiver", "outcome", "start_error_samples",
                     "end_error_samples", "min_scale", "max_scale"])
    for name, y, sigma in channels(x):
        for seed in range(100, 112):
            rng = np.random.default_rng(seed)
            onset = int(rng.integers(600, 5000))
            samples = np.pad(y, (onset, 800))
            samples += sigma * rng.standard_normal(len(samples))
            for mode in ("fixed", "tracked", "equalized"):
                r = receive(samples, track=mode != "fixed", equalize=mode == "equalized")
                outcome = "miss" if r is None else "match" if r.frame == frame else "wrong"
                measurements = [""] * 4 if not r else [
                    round(r.start-onset, 2), round(r.end-onset-len(x), 2),
                    round(min(r.scales), 6), round(max(r.scales), 6)]
                writer.writerow([name, seed, onset, mode, outcome, *measurements])
                if name == "stationary" and outcome != "match":
                    raise RuntimeError((name, seed, mode))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--decode", type=Path, help="decode one mono 48 kHz PCM16 file")
    parser.add_argument("--equalize", action="store_true", help="use preamble inverse filter on input")
    parser.add_argument("--output", type=Path, default=Path("out/janus-qual"))
    args = parser.parse_args()
    if args.decode:
        result = receive(read_wav(args.decode), equalize=args.equalize)
        if not result:
            sys.exit("No valid frame")
        print(result.frame.hex(), round(result.start), round(result.end))
    else:
        controls(args.output)
        trials()
