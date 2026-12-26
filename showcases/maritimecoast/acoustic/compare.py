#!/usr/bin/env python3
"""Compare ARDORA direct-path travel times with a pinned HydrOffice ISS cast."""

import argparse
import hashlib
import math
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SHA256 = "1e3dcc295adf1baedde4539f90f71aebdbf4c27eca41275db2188c684fefa449"


def read_cast(raw):
    """Read the SVPT variant used in this experiment, preserving sample order."""
    lines = raw.decode("ascii").splitlines()
    header = lines[0].split() if lines else []
    if len(header) != 11 or header[:2] != ["000", "SVPT"]:
        raise ValueError("Expected an ISS SVPT header")
    if len(lines) < 3 or int(header[8]) != len(lines) - 1:
        raise ValueError("Missing or unexpected depth samples")
    samples = []
    for line in lines[1:]:
        fields = line.split()
        if len(fields) not in (2, 4):
            raise ValueError("Expected depth and sound speed")
        depth, speed = map(float, fields[:2])
        if not math.isfinite(speed) or speed <= 0:
            raise ValueError("Expected finite positive speed in m/s")
        if not math.isfinite(depth) or depth < 0 or (samples and depth <= samples[-1][0]):
            raise ValueError("Expected strictly increasing nonnegative depths in metres")
        samples.append((depth, speed))
    if samples[-1][0] != float(header[9]):
        raise ValueError("Last sample does not match header depth")
    return samples


def segment_seconds(height, top_speed, bottom_speed):
    """Integrate dz / c(z) exactly for a segment with linear sound speed."""
    delta = bottom_speed - top_speed
    if delta == 0:
        return height / top_speed
    return height * math.log1p(delta / top_speed) / delta


def profile_seconds(samples):
    return math.fsum(segment_seconds(b - a, ca, cb)
                     for (a, ca), (b, cb) in zip(samples, samples[1:]))


def observed_seconds(lines):
    # INET IRadio enums TRANSMITTING=2 and RECEIVING=3. One isolated packet.
    states = {("AcousticComparison.source", "transmissionState:vector"): "2",
              ("AcousticComparison.receiver", "receptionState:vector"): "3"}
    vectors = {}
    starts = {"2": [], "3": []}
    for line in lines:
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector" and tuple(fields[2:4]) in states:
            if fields[4:] != ["ETV"]:
                raise ValueError("Expected event, time and value columns")
            vectors[fields[1]] = states[tuple(fields[2:4])]
        elif fields[0] in vectors and fields[3] == vectors[fields[0]]:
            starts[fields[3]].append(float(fields[2]))
    if len(starts["2"]) != 1 or len(starts["3"]) != 1:
        raise ValueError("Expected one transmission and one reception")
    delay = starts["3"][0] - starts["2"][0]
    if not math.isfinite(delay) or delay <= 0:
        raise ValueError("Expected a positive one-way delay")
    return delay


def simulate(mode, directory, height, speed, gradient):
    # Set z=0 at the shallow sample. No part of the ray leaves the cast.
    profile = "constant" if gradient is None else "linear"
    args = [str(ROOT / "bin/ardora"), f"--{mode}", "-u", "Cmdenv", "-c", "FixedNoise",
            "--simtime-resolution=ps", f"--result-dir={directory}",
            "--*.receiverPosition.initialX=0m", f"--*.receiverPosition.initialZ=-{height}m",
            '--*.radioMedium.propagation.typename="AcousticSspPropagation"',
            f'--*.radioMedium.propagation.profile="{profile}"',
            f"--*.radioMedium.propagation.propagationSpeed={speed}mps"]
    if gradient is not None:
        args.append(f"--*.radioMedium.propagation.soundSpeedGradient={gradient}")
    run = subprocess.run(args, cwd=ROOT / "showcases/acoustic", text=True,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if run.returncode:
        raise RuntimeError(run.stdout)
    vector, = directory.glob("*.vec")
    with vector.open() as stream:
        return observed_seconds(stream)


def compare(raw, mode, directory):
    if hashlib.sha256(raw).hexdigest() != SHA256:
        raise ValueError("Expected the pinned HydrOffice profile, check the SHA-256")
    samples = read_cast(raw)
    (top, first), (bottom, last) = samples[0], samples[-1]
    height = bottom - top
    reference = profile_seconds(samples)
    print(f"{len(samples)} depths from {top} to {bottom} m, profile delay {reference * 1000:.9f} ms")
    gradient = (last - first) / height
    for name, speed, slope in [("default", 1500, None), ("shallow", first, None),
                               ("linear", first, gradient)]:
        measured = simulate(mode, directory / name, height, speed, slope)
        expected = segment_seconds(height, speed, speed if slope is None else last)
        if abs(measured - expected) > 1e-12:
            raise ValueError(f"{name} simulation differs from analytical delay by more than 1 ps")
        print(f"{name:8} {measured * 1000:.9f} ms, difference {(measured - reference) * 1e6:+.6f} us")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cast", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    parser.add_argument("--results", type=Path, help="new directory for retained simulation results")
    args = parser.parse_args()
    raw = args.cast.read_bytes()
    if args.results:
        args.results.mkdir(parents=True)
        compare(raw, args.mode, args.results.resolve())
    else:
        with tempfile.TemporaryDirectory() as work:
            compare(raw, args.mode, Path(work))


if __name__ == "__main__":
    main()
