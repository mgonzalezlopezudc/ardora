# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a fresh campaign and verify each run before pooling."""
import argparse
import concurrent.futures
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

APP = ROOT/"src/ardora/applications"
BASE = ROOT/"audit/ocean/vi"
sys.path.insert(0, str(HERE.parent/"observatoryvi"))
import rescore


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cases(full):
    if not full:
        return [(899, p, 3, 32, 64, "pilot") for p in range(10)]
    result = [(s, p, 365, 32, 64, "paired") for s in range(900, 908) for p in range(10)]
    result += [(s, p, 365, 32, 64, "validation") for s in range(1000, 1008) for p in (1, 9)]
    result += [(1100, 9, d, n, width, "scale") for d, n, width in [(1, 1, 16), (7, 4, 32), (90, 8, 64)]]
    result += [(s, 9, 365, 32, 64, "district") for s in range(1101, 1117)]
    result += [(899, 9, 30, 32, 64, name) for name in
               ("control", "sound", "mixed", "cheap", "quick", "storm", "poor", "unserved",
                "fixed", "reactive", "forecast", "horizon", "neutral")]
    return result


def simulate(case, out):
    seed, policy, days, sectors, width, name = case
    folder = out/f"{name}-{seed}-{policy}-{sectors}"
    folder.mkdir()
    lines = subprocess.check_output([out/"campaign", *map(str, case), folder], text=True)
    row, = csv.DictReader(lines.splitlines())
    if tuple(int(row[k]) for k in ("seed", "policy", "days", "vehicles", "sites")) != (
            seed, policy, days, sectors, sectors*width) or row["scenario"] != name:
        raise ValueError(f"{case} wrong identity")
    scores = rescore.rescore(folder, days, False)
    if any(v != int(row[k]) for k, v in scores.items()):
        raise ValueError(f"{case} score mismatch")
    delays = [list(map(int, x.split(","))) for x in (folder/"hits.csv").read_text().splitlines()]
    if len(delays) != scores["hits"] or any(not 1 <= lag <= 12 for _, lag in delays):
        raise ValueError(f"{case} latency mismatch")
    if name == "paired":
        hashes = json.loads((BASE/"hashes.json").read_text())[f"{seed}-2"]
        if digest(folder/"events.csv") != hashes["events.csv"]:
            raise ValueError(f"{case} changed exposure")
        if policy <= 1:
            with (BASE/"detection/scores.csv").open() as stream:
                ref, = (r for r in csv.DictReader(stream) if int(r["seed"]) == seed
                        and r["rule"] == ("fixed", "seasonal")[policy])
            if digest(folder/"high.csv") != ref["high_sha256"] or row["received"] != ref["receipts"]:
                raise ValueError(f"{case} changed control")
    print(case, scores, flush=True)
    return dict(row, events=digest(folder/"events.csv"), flags=digest(folder/"high.csv")), delays


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--full", action="store_true")
    add_jobs(parser)
    parser.add_argument("--debug", action="store_true")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True)
    flags = ["-O0", "-g", "-D_GLIBCXX_ASSERTIONS"] if args.debug else ["-O3", "-fno-math-errno"]
    cmd = ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", *flags, "-I", ROOT/"src"]
    subprocess.run([*cmd, HERE/"campaign.cc", "-o", out/"campaign"], check=True)
    sources = [HERE/"campaign.cc", HERE/"run.py", Path(rescore.__file__), APP/"observatoryfleet/FleetEnvironment.h"]
    for folder in ("observatoryvi", "observatoryvii"):
        sources += list((APP/folder).glob("*.h"))
    manifest = dict(flags=flags, compiler=subprocess.check_output(["c++", "--version"], text=True).splitlines()[0],
                    files={str(p.relative_to(ROOT)): digest(p) for p in sources})
    (out/"manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=True)+"\n")
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        work = [pool.submit(simulate, case, out) for case in cases(args.full)]
        with (out/"runs.csv").open("w") as stream, (out/"latency.csv").open("w") as lat:
            lat.write("scenario,seed,policy,sites,slots20,slots40,slots60,slots80\n")
            for index, future in enumerate(work):
                row, delays = future.result()
                if not index:
                    writer = csv.DictWriter(stream, fieldnames=row, lineterminator="\n")
                    writer.writeheader()
                writer.writerow(row)
                stream.flush()
                counts = [sum(lag == i for _, lag in delays) for i in range(1, 5)]
                if sum(counts) != len(delays):
                    raise ValueError("unexpected age under two-slot witness rule")
                lat.write(",".join([row[k] for k in ("scenario", "seed", "policy", "sites")] + list(map(str, counts)))+"\n")


if __name__ == "__main__":
    main()
