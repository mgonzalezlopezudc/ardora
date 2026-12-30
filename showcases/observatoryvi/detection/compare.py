# SPDX-License-Identifier: LGPL-3.0-or-later
"""Replay the eight managed multimodal deployments with three shore detectors."""
import argparse
import concurrent.futures
import csv
import hashlib
import json
from pathlib import Path
import shutil
import statistics
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

BASE = ROOT / "audit/ocean/vi"
sys.path.insert(0, str(HERE.parent))
import rescore
from check import parse

RULES = ("fixed", "seasonal", "spatial")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def run(seed, out, baseline, hashes):
    case = out / str(seed)
    case.mkdir()
    lines = subprocess.check_output([out/"study", str(seed), "2", "365", "24", "1", case], text=True)
    row, = csv.DictReader(lines.splitlines())
    if parse(row) != parse(baseline):
        raise ValueError(f"{seed} deployment differs from archive")
    for name, expected in hashes.items():
        if digest(case/name) != expected:
            raise ValueError(f"{seed} {name} differs from archive")
    for rule in RULES:
        (case/rule).mkdir()
        shutil.copyfile(case/"events.csv", case/rule/"events.csv")
    with (case/"receipts.csv").open("rb") as stream:
        count = int(subprocess.check_output([out/"replay", str(seed)], cwd=case, stdin=stream))
    if count != int(row["vdes"]) + int(row["satellite"]):
        raise ValueError(f"{seed} incomplete replay")
    if digest(case/"fixed/high.csv") != hashes["high.csv"]:
        raise ValueError(f"{seed} reconstructed measurements failed fixed control")
    results = []
    for rule in RULES:
        scores = rescore.rescore(case/rule, 365, False)
        if rule == "fixed" and any(v != int(row[k]) for k, v in scores.items()):
            raise ValueError(f"{seed} fixed scores differ")
        results.append(dict(seed=seed, rule=rule, receipts=count, **scores,
                            unmatched=scores["alerts"]-scores["hits"],
                            high_sha256=digest(case/rule/"high.csv")))
    return results, digest(case/"receipts.csv")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    add_jobs(parser)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    cmd = ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O3", "-I", ROOT/"src"]
    for source in (HERE.parent/"study.cc", HERE/"replay.cc", HERE/"test.cc"):
        subprocess.run([*cmd, source, "-o", out/source.stem], check=True)
    subprocess.run([out/"test"], check=True)
    with (BASE/"runs.csv").open() as stream:
        cases = [r for r in csv.DictReader(stream) if r["policy"] == "2"]
    seeds = list(range(900, 908))
    if [int(r["seed"]) for r in cases] != seeds:
        raise ValueError("expected eight annual P2 runs")
    archived = json.loads((BASE/"hashes.json").read_text())
    rows, receipts = [], {}
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        futures = [pool.submit(run, s, out, r, archived[f"{s}-2"]) for s, r in zip(seeds, cases)]
        for seed, future in zip(seeds, futures):
            block, receipts[seed] = future.result()
            rows.extend(block)
            print(seed, [r["hits"] for r in block], flush=True)
    with (out/"scores.csv").open("w") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    sources = [HERE/name for name in ("AdaptiveAlarm.h", "compare.py", "test.cc", "replay.cc")]
    sources += [HERE.parent/"study.cc", HERE.parent/"rescore.py", HERE.parent/"check.py", BASE/"runs.csv", BASE/"hashes.json"]
    sources.append(ROOT/"src/ardora/applications/observatoryfleet/FleetEnvironment.h")
    sources += list((ROOT/"src/ardora/applications/observatoryvi").glob("*.h"))
    manifest = dict(compiler=subprocess.check_output(["c++", "--version"], text=True).splitlines()[0],
                    receipts=receipts, files={str(p.relative_to(ROOT)): digest(p) for p in sources})
    (out/"manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=True)+"\n")
    for rule in RULES:
        group = [r for r in rows if r["rule"] == rule]
        print(rule, sum(r["hits"] for r in group), sum(r["unmatched"] for r in group))
        if rule != "fixed":
            diff = [(r["hits"]-b["hits"])*100/365 for r, b in zip(group, previous)]
            print("paired recall difference in points", statistics.mean(diff), min(diff), max(diff))
        previous = group


if __name__ == "__main__":
    main()
