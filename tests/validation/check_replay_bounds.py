#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reject invalid replay records and off-grid transmissions using an existing Red profile."""
import argparse
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
SHOW = ROOT / "showcases/oceanphysics"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", required=True, choices=("release", "debug"))
    parser.add_argument("--physics", required=True, type=Path, help="output of showcases/oceanphysics/check.py")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    good = (SHOW / "red_2.trace").read_text()
    cases = [
        ("Empty", "", "Invalid or empty acoustic replay file", []),
        ("BadHeader", "1 1", "Invalid replay frame dimensions", []),
        ("MissingPhase", "2 1 1 2", "Invalid replay phase", []),
        ("NegativePower", "2 1 0 0 0 0 0 0 -0.5", "Invalid replay tap", []),
        ("TotalPower", "2 2 0 0 0 0 0 0 0.6 0.001 0.6", "Replay taps must start at zero", []),
        ("Spread", "2 2 0 0 0 0 0 0 0.6 0.010 0.4", "Replay spread must be shorter", []),
        ("Early", good, "Transmission precedes replay", ["--*.radioMedium.propagation.replayStart=1.1s"]),
        ("OffGrid", good, "Transmission outside replay samples", ["--*.radioMedium.propagation.replayPeriod=0.11s"]),
        ("Truncated", good.splitlines()[0], "Transmission outside replay samples", []),
    ]
    for name, data, reason, extra in cases:
        folder = out / name
        folder.mkdir()
        for filename in ("waveform-per.csv", "waveform-profile.txt"):
            shutil.copyfile(args.physics / "Red" / filename, folder / filename)
        trace = folder / "probe.trace"
        trace.write_text(data)
        command = ["ardora", "--" + args.mode, "-u", "Cmdenv", "-f", str(SHOW / "omnetpp.ini"),
                   "-c", "Red", "--result-dir=" + str(folder),
                   f'--*.radioMedium.propagation.replayFile="{trace}"', *extra]
        run = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
        log = run.stdout + run.stderr
        (folder / "run.log").write_text(log)
        if not run.returncode or reason not in log:
            raise ValueError(f"Expected {reason} in {folder}/run.log")
    print(f"Verified {len(cases)} replay rejection cases in {args.mode} mode")


if __name__ == "__main__":
    main()
