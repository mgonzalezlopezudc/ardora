# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run controls against an existing fresh campaign directory."""
import json
from pathlib import Path
import subprocess
import sys
import analyze
import run

out = Path(sys.argv[1]).resolve()
manifest = json.loads((out/"manifest.json").read_text())
for source, expected in manifest["files"].items():
    if run.digest(run.ROOT/source) != expected:
        raise ValueError(f"{source} changed since simulation")
cmd = ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", *manifest["flags"], "-I", run.ROOT/"src"]
subprocess.run([*cmd, run.HERE/"controls.cc", "-o", out/"controls"], check=True)
with (out/"detectors.csv").open("w") as stream:
    subprocess.run([out/"controls"], stdout=stream, check=True)
detectors = analyze.read(out/"detectors.csv")
if len(detectors) != 7 or detectors != analyze.read(run.ROOT/"audit/ocean/vii/detectors.csv"):
    raise ValueError("unexpected detector control")
for row in analyze.read(out/"runs.csv"):
    analyze.verify_totals(row)
for path in ("attribution/test.py", "channel/solver_checks.py", "channel/test_calibrate.py",
             "channel/synthetic_controls.py"):
    subprocess.run([sys.executable, run.HERE/path], check=True)
