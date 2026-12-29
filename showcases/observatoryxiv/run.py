# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the four native waiting policies and replay their decisions and warnings."""
import argparse
import csv
import gzip
import io
import json
from pathlib import Path
import sys
import tarfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from showcases.observatoryxiv.campaign import DESIGN, HERE, ROOT, check, digest, simulate, verify
from showcases.observatoryxiv.native import analyze
from showcases.observatoryxiv.study import counterfactual, matched_pairs

REFERENCE = ROOT / "audit/ocean/xiii"
CONTROLS = {
    ("CoastRestore", "existing"): "CoastRestore", ("CoastRestore", "coast"): "CoastRestoreAlone",
    ("NoCoast", "existing"): "NoCoast", ("NoCoast", "coast"): "NoShore",
    ("Healthy", "existing"): "Healthy", ("Healthy", "coast"): "CoastAlone",
    ("ShipDelay", "existing"): "ShipDelay", ("ShipDelay", "coast"): "NoShore",
}


def table(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def compare_controls(out):
    for name in ("packets.csv", "summary.csv"):
        before, after = table(REFERENCE / name), table(out / name)
        for key, original in CONTROLS.items():
            baseline = [r for r in before if r["case"] == original]
            observed = [r for r in after if (r["scenario"], r["policy"]) == key]
            check(baseline and len(baseline) == len(observed), f"{key}: incomplete XIII control")
            for old, new in zip(baseline, observed):
                for field in old.keys() - {"case"}:
                    check(old[field] == new[field], f"{key}: changed XIII {name} field {field}")


def archive(out, runs):
    # Keep both endpoint traces, all choices and the native scalar lines
    # needed to distinguish local expiry from a rejected shore arrival.
    nodes = ("gateway.app[0]", "gateway.app[1]", "gateway.agent", "collector.agent", "collector.app[0]",
             "shore.agent", "shore.app[0]", "shore.app[2]", "satellite.satApp")
    prefixes = tuple(f"scalar RecoveryNetwork.{node} ".encode() for node in nodes)
    with gzip.GzipFile(out / "raw.tar.gz", "wb", mtime=0) as compressed, \
            tarfile.open(fileobj=compressed, mode="w") as tar:
        for run in runs:
            folder = Path(run["scenario"], run["policy"])
            raw = {name: (out / folder / name).read_bytes() for name in run["hashes"] if name.endswith(".csv")}
            with (out / folder / (run["metadata"]["config"] + ".sca")).open("rb") as stream:
                raw["counters.txt"] = b"".join(line for line in stream if line.startswith(prefixes)
                                                or b".energyStorage powerConsumption:timeavg " in line)
            for name, data in raw.items():
                info = tarfile.TarInfo((folder / name).as_posix())
                info.size = len(data)
                tar.addfile(info, io.BytesIO(data))


def report(out):
    env, runs = verify(out)
    packets, summary, histories = [], [], {}
    for case, policy in DESIGN:
        rows, metrics, trace = analyze(out / case / policy, case, policy)
        packets.extend(rows)
        summary.append(metrics)
        histories[case, policy] = trace
    counterfactual(histories)
    choices = [dict(scenario=c, policy=p, **row) for (c, p), trace in histories.items() for row in trace]
    pairs, resilience = matched_pairs(summary)
    tables = dict(packets=packets, summary=summary, choices=choices, pairs=pairs, resilience=resilience)
    for name, rows in tables.items():
        with (out / f"{name}.csv").open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
            writer.writeheader()
            for row in rows:
                writer.writerow({k: round(v, 9) if isinstance(v, float) else v for k, v in row.items()})
    compare_controls(out)
    archive(out, runs)
    record = {k: env[k] for k in ("revision", "mode", "binary_sha256", "inet_binary_sha256", "inputs",
                                  "feature_state_sha256", "python", "system", "cpu", "threads", "compiler", "inet")}
    log = (out / "CoastRestore/existing/simulation.log").read_text()
    record["omnetpp"] = next(line for line in log.splitlines() if line.startswith("Version:")).split(", edition:")[0]
    for path in (HERE / "run.py", HERE / "native.py", HERE / "study.py", HERE.parent / "observatoryxiii/study.py",
                 HERE.parent / "observatoryxi/model.py", HERE.parent / "observatoryviii/decisions.py",
                 ROOT / "examples/maritimegateway/scripts/observation_freshness.py",
                 REFERENCE / "packets.csv", REFERENCE / "summary.csv"):
        record["inputs"][str(path.relative_to(ROOT))] = digest(path)
    record["runs"] = []
    for run in runs:
        meta = {k: run["metadata"][k] for k in ("config", "run", "seed", "events", "horizon_s")}
        hashes = {k: v for k, v in run["hashes"].items() if k.endswith(".csv")}
        record["runs"].append(dict(policy=run["policy"], **meta, captures=hashes))
    record["outputs"] = {f"{name}.csv": digest(out / f"{name}.csv") for name in tables}
    record["outputs"]["raw.tar.gz"] = digest(out / "raw.tar.gz")
    (out / "record.json").write_text(json.dumps(record, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    options = parser.add_mutually_exclusive_group()
    options.add_argument("--mode", choices=["release", "debug"], default="release")
    options.add_argument("--replay", action="store_true", help="verify and rescore a saved native campaign")
    args = parser.parse_args()
    output = args.out.resolve()
    if not args.replay:
        simulate(output, args.mode)
    report(output)
