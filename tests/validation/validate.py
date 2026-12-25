"""Check the six standalone receiver references and retain the evidence."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
# Fixed before the standalone runs. See doc/project/evidence/model/acoustic/per-receiver.md.
PER = {"SyntheticPer01": (0.1, 913, 1089), "SyntheticPer05": (0.5, 4853, 5147),
       "SyntheticPer09": (0.9, 8911, 9087)}
# Published to 0.001 dBm in the maritime propagation showcase.
POWER = {"FreeSpace": -46.639, "LossyFlatSea": -51.598, "SphericalEarth": -119.660}
TOLERANCE_DB = 0.0005


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def one(items):
    item, = items
    return item


def evaluate(config, rows):
    acoustic = config in PER
    for name, value in (("configname", config), ("runnumber", "0"), ("seedset", "42" if acoustic else "0")):
        actual = one(r["attrvalue"] for r in rows if r["type"] == "runattr" and r["attrname"] == name)
        if actual != value:
            raise ValueError(f"{name}: expected {value}, got {actual}")
    if len({r["run"] for r in rows}) != 1:
        raise ValueError("Mixed run identities")
    if acoustic:
        def count(name):
            return int(one(r["value"] for r in rows if r["type"] == "scalar"
                           and r["module"] == "AcousticPerValidation.receiver.receiver" and r["name"] == name))
        attempts = count("PER attempts")
        failures = count("PER failures")
        outside = count("PER outside table range")
        probability, low, high = PER[config]
        return dict(probability=probability, failures=failures, attempts=attempts, outside=outside,
                    interval=[low, high], passed=attempts == 10000 and outside == 0 and low <= failures <= high)
    vector = one(r for r in rows if r["type"] == "vector" and r["module"] == "MaritimePropagation.receiver"
                 and r["name"] == "desiredSignalPower:vector")
    watts = list(map(float, vector["vecvalue"].split()))
    times = list(map(float, vector["vectime"].split()))
    if (len(times) != 2 or not 0 <= times[0] < times[1] <= 3 or len(watts) != 2
            or any(not math.isfinite(w) or w <= 0 for w in watts)):
        raise ValueError("Expected two positive, finite power samples at distinct times within 3 s")
    dbm = [10 * math.log10(w) + 30 for w in watts]
    return dict(times_s=times, watts=watts, dbm=dbm, reference_dbm=POWER[config], tolerance_db=TOLERANCE_DB,
                passed=all(abs(value - POWER[config]) <= TOLERANCE_DB for value in dbm))


def run_case(config, mode, output, record):
    acoustic = config in PER
    folder = HERE / ("acoustic" if acoustic else "wireless/maritimepropagation")
    work = output / config
    work.mkdir()
    cmd = [str(ROOT / "bin/ardora"), "--" + mode, "-u", "Cmdenv", "-c", config,
           "-r", "0", "--result-dir=" + str(work)]
    record.update(command=cmd, cwd=str(folder))
    with (work / "simulation.log").open("w") as log:
        subprocess.run(cmd, cwd=folder, stdout=log, stderr=subprocess.STDOUT, check=True)
    data = one(work.glob("*.sca" if acoustic else "*.vec"))
    export = work / "results.csv"
    subprocess.run(["opp_scavetool", "export", "-F", "CSV-R", "-o", str(export), str(data)], check=True)
    with export.open(newline="") as stream:
        record.update(evaluate(config, list(csv.DictReader(stream))))


def validate(mode, output, jobs):
    # Each simulator and export owns a directory. Retain all six verdicts in
    # reference order even when a case fails or finishes out of order.
    def check(config):
        record = {"passed": False}
        try:
            run_case(config, mode, output, record)
        except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
            record["error"] = str(error)
        return record

    cases = {}
    configs = [*PER, *POWER]
    with ThreadPoolExecutor(max_workers=min(jobs, len(configs))) as pool:
        for config, record in zip(configs, pool.map(check, configs)):
            cases[config] = record
            print(config, "PASS" if record["passed"] else "FAIL", record.get("error", ""), flush=True)
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--jobs", type=int, default=1, help="concurrent receiver configurations")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    output = args.output.resolve() if args.output else Path(tempfile.mkdtemp(prefix="ardora-validation-"))
    if args.output:
        output.mkdir(parents=True)
    print(f"Evidence in {output}", flush=True)
    suffix = "_dbg.so" if args.mode == "debug" else ".so"
    libraries = [ROOT / "src" / ("libARDORA" + suffix), Path(os.environ["INET_ROOT"]) / "src" / ("libINET" + suffix)]
    inputs = [HERE / "package.ned", HERE / "wireless/maritimepropagation/omnetpp.ini"]
    inputs += [HERE / "acoustic" / name for name in
               ("omnetpp.ini", "AcousticPerValidation.ned", "profile.txt", "per01.csv", "per05.csv", "per09.csv")]
    inputs += [HERE / "validate.py", ROOT / "showcases/wireless/maritimepropagation/link-budget.ini",
               ROOT / "showcases/wireless/maritimepropagation/MaritimePropagation.ned"]
    evidence = dict(revision=None, changes=None, mode=args.mode,
                    libraries={str(p): digest(p) for p in libraries})
    if (ROOT / ".git").exists():
        evidence.update(revision=subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                        changes=subprocess.check_output(["git", "status", "--short"], cwd=ROOT, text=True).splitlines())
    evidence["inputs"] = {str(p.relative_to(ROOT)): digest(p) for p in inputs}
    for path in inputs:
        target = output / "inputs" / path.relative_to(ROOT)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(path.read_bytes())
    evidence["cases"] = validate(args.mode, output, args.jobs)
    evidence["unchanged"] = (all(digest(p) == evidence["libraries"][str(p)] for p in libraries)
                             and all(digest(p) == digest(output / "inputs" / p.relative_to(ROOT)) for p in inputs))
    evidence["passed"] = evidence["unchanged"] and all(r["passed"] for r in evidence["cases"].values())
    (output / "report.json").write_text(json.dumps(evidence, indent=2, allow_nan=False) + "\n")
    return 0 if evidence["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
