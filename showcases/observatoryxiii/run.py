# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run Observatory XIII's complete service matrix and timed interruptions."""
import argparse
import csv
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "tests/maritime")]
from evidence import digest, result_metadata
from research import environment
from showcases.observatoryxii.run import STOP, check

# Bits use the native readiness mask. UDP is always closed in this survey.
TER, SAT, DTN = 2, 4, 8
MATRIX = {
    "Healthy": TER | SAT | DTN,
    "NoCoast": SAT | DTN,
    "NoSatellite": TER | DTN,
    "NoCollector": TER | SAT,
    "CoastAlone": TER,
    "SatelliteAlone": SAT,
    "ShipAlone": DTN,
    "NoShore": 0,
}
INTERRUPTIONS = ("RelayRestart", "RelayRecovery", "GatewayRestart", "CoastRestore",
                 "CoastRestoreSat", "CoastRestoreShip", "CoastRestoreAlone", "ShipDelay")
CASES = (*MATRIX, *INTERRUPTIONS)


def inputs():
    paths = [HERE / "omnetpp.ini", HERE / "RecoveryNetwork.ned", Path(__file__)]
    for folder in ("observatoryxii", "contactstudy", "maritimegatewayvde/unified", "maritimegatewayvde/adaptive"):
        paths.append(HERE.parent / folder / "omnetpp.ini")
        paths.extend((HERE.parent / folder).glob("*.ned"))
    paths.extend((HERE.parent / "observatoryxii/interfaces.xml", HERE.parent / "observatoryxii/run.py",
                  ROOT / "tests/maritime/evidence.py", ROOT / "tests/maritime/research.py"))
    return {str(p.relative_to(ROOT)): digest(p) for p in sorted(paths)}


def simulate(out, mode):
    out.mkdir(parents=True, exist_ok=False)
    env = environment(mode)
    env["inputs"] = inputs()
    (out / "environment.json").write_text(json.dumps(env, indent=2))
    runs = []
    for case in CASES:
        work = out / case
        work.mkdir()
        command = ["ardora", "--" + mode, "-u", "Cmdenv", "-c", case, "-r", "0", f"--result-dir={work}"]
        with (work / "simulation.log").open("w") as log:
            subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=180)
        metadata = result_metadata(work)
        check((metadata["config"], metadata["run"], metadata["seed"], metadata["horizon_s"]) ==
              (case, 0, 0, str(STOP)), f"{case}: wrong native run")
        hashes = {p.name: digest(p) for p in work.iterdir() if p.suffix in (".csv", ".log", ".vec", ".sca")}
        runs.append(dict(case=case, command=command, metadata=metadata, hashes=hashes))
        (out / "runs.json").write_text(json.dumps(runs, indent=2))
    check(inputs() == env["inputs"] and all(digest(Path(env[key])) == env[key + "_sha256"]
                                           for key in ("binary", "inet_binary")), "Changed simulation inputs")


def report(out):
    from showcases.observatoryxiii.study import analyze, resilience

    env = json.loads((out / "environment.json").read_text())
    runs = json.loads((out / "runs.json").read_text())
    check(env["inputs"] == inputs() and tuple(r["case"] for r in runs) == CASES, "Incomplete or incompatible study")
    packets, summary = [], []
    for run in runs:
        case = run["case"]
        work = out / case
        required = {case + end for end in (".sca", ".vec", ".csv", "-dtn.csv")} | {"simulation.log"}
        check(set(run["hashes"]) == required and all(digest(work / f) == h for f, h in run["hashes"].items())
              and result_metadata(work) == run["metadata"] and "--" + env["mode"] in run["command"],
              f"{case}: changed native evidence")
        rows, metrics = analyze(work, case)
        packets.extend(rows)
        summary.append(metrics)
    tables = {"packets": packets, "summary": summary, "resilience": resilience(summary)}
    for name, rows in tables.items():
        with (out / f"{name}.csv").open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
            writer.writeheader()
            for row in rows:
                writer.writerow({k: round(v, 9) if isinstance(v, float) else v for k, v in row.items()})
    record = {k: env[k] for k in ("revision", "mode", "binary_sha256", "inet_binary_sha256", "inputs",
                                  "feature_state_sha256", "python")}
    for p in (HERE / "study.py", HERE.parent / "observatoryxi/model.py", HERE.parent / "observatoryviii/decisions.py",
              ROOT / "examples/maritimegateway/scripts/observation_freshness.py"):
        record["inputs"][str(p.relative_to(ROOT))] = digest(p)
    record["runs"] = [{k: run["metadata"][k] for k in ("config", "run", "seed", "events", "horizon_s")} for run in runs]
    record["outputs"] = {name + ".csv": digest(out / f"{name}.csv") for name in tables}
    (out / "record.json").write_text(json.dumps(record, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    options = parser.add_mutually_exclusive_group()
    options.add_argument("--mode", choices=["release", "debug"], default="release")
    options.add_argument("--replay", action="store_true", help="recheck and score an existing run directory")
    args = parser.parse_args()
    output = args.out.resolve()
    if not args.replay:
        simulate(output, args.mode)
    report(output)
