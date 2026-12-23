"""Time ARDORA analysis commands on fixed inputs, without running OMNeT++."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
from dataclasses import dataclass
import hashlib
import importlib.metadata
import json
import lzma
import os
from pathlib import Path
import platform
import resource
import statistics
import subprocess
import sys
import tempfile
import time

from evidence import digest
from maritime import HERE, ROOT, STUDIES, load_study_bundle, require, validate_navigation_replay

sys.path.insert(0, str(ROOT / "doc/project/enforcement"))
from check_standards import pins
sys.path.pop(0)


AIS = "showcases/ais/trafficdensity/analyze-traffic-density.py"
FLEET = "showcases/vdes/constellation/fleet_study.py"
STANDARDS = "doc/project/enforcement/check_standards.py"
THREADS = {"OPENBLAS_NUM_THREADS": "1", "OMP_NUM_THREADS": "1", "MKL_NUM_THREADS": "1"}


@dataclass(frozen=True)
class Workload:
    name: str
    script: str
    options: tuple
    paths: tuple
    inputs: tuple

    def fingerprint(self):
        # Relocating a recording must not change its identity.
        # Only the source pins and requested clauses in archive.md affect the check.
        inputs = list(pins()) if self.script == STANDARDS else [digest(path) for path in self.inputs]
        data = [self.script, self.options, inputs]
        return hashlib.sha256(json.dumps(data).encode()).hexdigest()


def study_workloads(root):
    """Use the current checkers and validate the saved campaign before timing it."""
    manifest = json.loads((root / "studies.json").read_text())
    mode = json.loads((root / "environment.json").read_text())["mode"]
    require(mode in ("release", "debug"), "Unknown study mode")
    expected = {entry[0] for entries in STUDIES.values() for entry in entries}
    require(manifest and manifest.keys() <= expected, "Empty or unknown study selection")
    for suite, entries in STUDIES.items():
        if not any(entry[0] in manifest for entry in entries):
            continue
        for name, folder, groups, checker, options in entries:
            paths, runs, inputs, env = load_study_bundle(root, name, groups, mode)
            files = [directory / "results.json" for directory in paths]
            files.extend(next(directory.glob("*.vec")) for directory in runs.values())
            if suite == "navigation":
                validate_navigation_replay(folder, inputs, env)
                files.append(ROOT / "showcases" / folder / "fusion-route.txt")
            yield Workload(name, f"showcases/{folder}/{checker}", options, tuple(paths), tuple(files))


def child_cpu():
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    return usage.ru_utime + usage.ru_stime


def measure(case):
    command = [sys.executable, str(ROOT / case.script), *case.options, *map(str, case.paths)]
    env = dict(os.environ, **THREADS, PYTHONHASHSEED="0", PYTHONDONTWRITEBYTECODE="1")
    # GNU time launches the checker from a small process. Measuring the direct
    # child of this Python driver can include the driver's own RSS at fork.
    with tempfile.NamedTemporaryFile() as rss:
        command = ["/usr/bin/time", "-f", "%M", "-o", rss.name, *command]
        cpu = child_cpu()
        start = time.monotonic()
        output = subprocess.check_output(command, env=env, cwd=ROOT)
        elapsed = time.monotonic() - start
        sample = dict(cpu_s=child_cpu() - cpu, elapsed_s=elapsed, peak_rss_kib=int(rss.read()))
    require(output.strip(), f"{case.name}: empty checker output")
    return hashlib.sha256(output).hexdigest(), sample


def benchmark(case, repeats):
    before = case.fingerprint()
    expected, _ = measure(case)  # Warm file caches and establish the expected stdout.
    samples = []
    for _ in range(repeats):
        result, sample = measure(case)
        require(result == expected, f"{case.name}: inconsistent checker output")
        samples.append(sample)
    require(case.fingerprint() == before, f"{case.name}: input changed during replay")
    medians = {key: statistics.median(row[key] for row in samples) for key in samples[0]}
    return dict(script=case.script, options=case.options, inputs=[path.name for path in case.paths],
                input_sha256=before, stdout_sha256=expected, samples=samples, median=medians)


def compare(report, baseline):
    require(report["schema"] == baseline["schema"], "Incompatible benchmark report")
    current, previous = report["workloads"], baseline["workloads"]
    require(current.keys() == previous.keys(), "Different workload selections")
    for name, row in current.items():
        old = previous[name]
        require(row["input_sha256"] == old["input_sha256"], f"{name}: different inputs")
        require(row["stdout_sha256"] == old["stdout_sha256"], f"{name}: different checker output")
        require(all(old["median"][key] > 0 for key in row["median"]), f"{name}: invalid baseline median")
        row["change_percent"] = {key: 100 * (value / old["median"][key] - 1)
                                 for key, value in row["median"].items()}
    report["baseline_revision"] = baseline["revision"]
    if report["environment"] != baseline["environment"]:
        print("Warning: benchmark environments differ. Check the reports before interpreting changes.",
              file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "results/script-benchmarks.json")
    parser.add_argument("--baseline", type=Path, help="compare medians with a previous JSON report")
    parser.add_argument("--repeat", type=int, default=3, help="measured passes after one warm-up")
    parser.add_argument("--ais", type=Path, help="additional complete AIS recording with arrivals")
    parser.add_argument("--studies", type=Path, help="saved navigation or cooperation suite directory")
    parser.add_argument("--standards", action="store_true", help="also check the local standards archive")
    args = parser.parse_args()
    if not sys.platform.startswith("linux") or sys.flags.optimize or os.environ.get("PYTHONOPTIMIZE"):
        parser.error("use Linux with Python assertions enabled")
    if args.repeat < 1:
        parser.error("--repeat must be positive")
    fixture = HERE / "data/CompareLowLoad-0.csv.xz"
    if any(path and args.output.resolve() == path.resolve() for path in (args.baseline, args.ais, fixture)):
        parser.error("choose an output distinct from the baseline and AIS inputs")
    if args.studies and args.output.resolve().is_relative_to(args.studies.resolve()):
        parser.error("write the report outside the saved studies")
    if not os.access("/usr/bin/time", os.X_OK):
        parser.error("install GNU time at /usr/bin/time")
    baseline = json.loads(args.baseline.read_text()) if args.baseline else None

    def git(*options):
        return subprocess.check_output(["git", *options], cwd=ROOT, text=True).strip()

    cpu_info = Path("/proc/cpuinfo").read_text().splitlines()
    cpu = next((line.split(":", 1)[1].strip() for line in cpu_info if line.startswith("model name")),
               platform.machine())
    environment = dict(python=platform.python_version(), numpy=importlib.metadata.version("numpy"),
                       platform=platform.platform(), cpu=cpu, threads=THREADS)
    report = dict(schema=1, revision=git("rev-parse", "HEAD"), dirty=bool(git("status", "--porcelain")),
                  environment=environment, repeats=args.repeat, workloads={})
    with tempfile.TemporaryDirectory() as work:
        recording = Path(work) / "CompareLowLoad-0.csv"
        recording.write_bytes(lzma.decompress(fixture.read_bytes()))
        cases = [
            Workload("ais-101", AIS, ("--overlap",), (recording,), (recording,)),
            Workload("vdes-fleet", FLEET, ("--satellites", "8", "16", "--stations", "4", "--horizon-s", "240"),
                     (), (ROOT / FLEET,)),
        ]
        if args.ais:
            cases.append(Workload("ais-extra", AIS, ("--overlap",), (args.ais.resolve(),), (args.ais,)))
        if args.studies:
            cases.extend(study_workloads(args.studies.resolve()))
            capture = json.loads((args.studies / "environment.json").read_text())
            report["study_capture"] = {key: capture[key] for key in ("revision", "mode", "sha256", "inet_sha256")}
        if args.standards:
            cases.append(Workload("standards", STANDARDS, (), (), ()))
        for case in cases:
            print(f"Measuring {case.name}", flush=True)
            report["workloads"][case.name] = benchmark(case, args.repeat)

    if args.baseline:
        compare(report, baseline)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")
    label = "   Changes vs baseline (CPU, wall, RSS)" if args.baseline else ""
    print(f"{'Workload':24} {'CPU (s)':>9} {'Wall (s)':>9} {'RSS (MiB)':>10}{label}")
    for name, row in report["workloads"].items():
        m = row["median"]
        changes = "".join(f"   {change:+.1f}%" for change in row.get("change_percent", {}).values())
        print(f"{name:24} {m['cpu_s']:9.3f} {m['elapsed_s']:9.3f} {m['peak_rss_kib']/1024:10.1f}{changes}")
    print(args.output)


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
