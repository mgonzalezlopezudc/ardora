#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the endurance study from a validated native contact window."""

import argparse
import hashlib
import importlib.util
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
NATIVE = HERE.parent / "nativeobservatory/check.py"


def run(out, mode, sites, study):
    out.mkdir(parents=True)
    spec = importlib.util.spec_from_file_location("native_window", NATIVE)
    native = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(native)
    contacts = native.read_sites(sites)
    # This experiment uses the canonical window. Independent loss-mask
    # sensitivity inputs must never silently replace its recorded outcomes.
    observed = native.decode("Fleet", (sites.parent / "Fleet.log").read_text())
    if contacts != observed:
        raise ValueError("Native replay differs from Fleet.log")
    times = [float(r["delivered_s"]) - float(r["offered_s"]) if r["delivered_s"] else -1 for r in contacts]
    (out / "contacts.txt").write_text("".join(f"{x:.9f}\n" for x in times))
    first, count, days = (700, 30, 90) if study else (699, 1, 3)
    files = [
        sites,
        NATIVE,
        HERE / "deployment.cc",
        HERE / "traffic_test.cc",
        HERE / "calibration.py",
        HERE / "check.py",
        HERE.parent / "coastalchannel/channel-v3.txt",
        HERE.parent / "underwater/coruna/data/depth.csv",
    ]
    files += list((ROOT / "src/ardora/applications/observatoryiv").glob("*.h"))
    files += [
        ROOT / "src/ardora" / p
        for p in (
            "applications/observatoryfleet/FleetEnvironment.h",
            "applications/observatoryfleet/Mission.h",
            "applications/oceannavigation/Navigation.h",
            "physicallayer/wireless/coastal/CoastalChannel.h",
        )
    ]
    files.append(HERE / "verify.py")
    files.extend(
        [
            NATIVE.parent / "omnetpp.ini",
            NATIVE.parent / "NativeObservatory.ned",
            ROOT / "src/ardora/applications/nativeobservatory/NativeContact.cc",
        ]
    )
    hashes = {
        ("sites.csv" if p == sites else str(p.relative_to(ROOT))): hashlib.sha256(p.read_bytes()).hexdigest()
        for p in files
    }
    hashes["Fleet.log"] = hashlib.sha256((sites.parent / "Fleet.log").read_bytes()).hexdigest()
    manifest = {
        "mode": mode,
        "days": days,
        "expected": [[s, p] for s in range(first, first + count) for p in range(3)],
        "sha256": hashes,
    }
    (out / "manifest.json").write_text(json.dumps(manifest, sort_keys=True, indent=2) + "\n")
    flags = ["-O2", "-DNDEBUG"] if mode == "release" else ["-O0", "-g", "-D_GLIBCXX_ASSERTIONS"]
    for name in ("traffic_test", "deployment"):
        subprocess.run(
            [
                "c++",
                "-std=c++17",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-I",
                ROOT / "src",
                *flags,
                HERE / (name + ".cc"),
                "-o",
                out / name,
            ],
            check=True,
        )
        subprocess.run([out / name], cwd=HERE, check=True)
    subprocess.run(
        [sys.executable, HERE / "calibration.py", "--output", out / "calibration"],
        stdout=subprocess.DEVNULL,
        check=True,
    )
    subprocess.run(
        [
            "/usr/bin/time",
            "-o",
            out / "cost.txt",
            "-f",
            "%e %M",
            out / "deployment",
            out / "contacts.txt",
            str(first),
            str(count),
            str(days),
            out,
        ],
        cwd=HERE,
        check=True,
    )
    subprocess.run([sys.executable, HERE / "verify.py", out], check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", choices=("release", "debug"), required=True)
    parser.add_argument("--sites", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--study", action="store_true")
    a = parser.parse_args()
    run(a.output.resolve(), a.mode, a.sites.resolve(), a.study)
