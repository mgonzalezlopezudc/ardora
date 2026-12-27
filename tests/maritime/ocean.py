# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the underwater programme with matching libraries and archive behavioral evidence."""

import json
from pathlib import Path
import sys

from evidence import digest

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SHOW = ROOT / "showcases"


def verify_ocean(output, mode, jobs, run_command):
    root = output / "ocean"
    root.mkdir()
    flags = ["--mode", mode]
    commands = [
        ("devices", "livingocean", ["programme.py", str(root / "devices"), *flags]),
        ("living", "livingocean", ["check.py", "--output", str(root / "living"), *flags]),
        ("cooperative", "livingocean", ["cooperative.py", str(root / "living")]),
        ("access", "oceanaccess", ["check.py", "--output", str(root / "access"), "--jobs", str(jobs), *flags]),
        ("policies", "oceanaccess", ["pilots.py", str(root / "access")]),
        ("transfer", "oceantransfer", ["check.py", str(root / "transfer"), *flags]),
        ("parity", "oceantransfer", ["compare.py", str(root / "parity"), *flags]),
        ("docking", "oceantransfer", ["dock.py", str(root / "docking"), *flags]),
        ("feedback", "acousticchannels", ["check_reception_end.py", mode]),
    ]
    for name, folder, args in commands:
        run_command([sys.executable, *args], SHOW / folder, root / (name + ".log"))
    run_command(["env", f"MODE={mode}", sys.executable, "-m", "unittest", "discover", "-v"],
                SHOW / "livingocean", root / "units.log")
    for name in ("bands", "doppler"):
        run_command([sys.executable, f"check_{name}.py"], ROOT / "tests/validation/acoustic", root / (name + ".log"))
    report = summarize(root)
    metadata = json.loads((output / "environment.json").read_text())
    for name, key in (("library", "sha256"), ("inet_library", "inet_sha256")):
        if digest(Path(metadata[name])) != metadata[key]:
            raise ValueError(f"{name} changed during the campaign")
    (output / "ocean.json").write_text(json.dumps(report, indent=2, sort_keys=True, allow_nan=False) + "\n")


def summarize(root):
    expected = json.loads((HERE / "ocean-fingerprints.json").read_text())
    if set(expected) != {"Full", "Suppress", "Lost", "Missed", "Outage"}:
        raise ValueError("Unexpected observation fingerprint inventory")
    fingerprints = {}
    for case, baseline in expected.items():
        fingerprints[case] = digest(root / "living" / case / "observations.csv")
        if fingerprints[case] != baseline:
            raise ValueError(f"Observation stream changed in {case}")
    table = digest(root / "living/results.csv")
    if table != digest(SHOW / "livingocean/results.csv"):
        raise ValueError("Living Ocean results differ from the checked comparison")
    report = {"streams": fingerprints, "table": table}
    for study in ("transfer", "parity", "docking", "devices"):
        report[study] = json.loads((root / study / "results.json").read_text())
    report["cooperative"] = json.loads((root / "cooperative.log").read_text())
    report["policies"] = (root / "policies.log").read_text().splitlines()
    report["feedback"] = [line for line in (root / "feedback.log").read_text().splitlines()
                          if line.startswith(("End", "Start"))]
    if len(report["feedback"]) != 7:
        raise ValueError("Missing or unexpected receiver comparison")
    report["access"] = (root / "access.log").read_text().splitlines()[1:]
    return report
