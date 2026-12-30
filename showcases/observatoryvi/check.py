# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run native controls before the paired Observatory VI experiment."""
import argparse
import concurrent.futures
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

import rescore
import arrivals

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

APP = ROOT/"src/ardora/applications"
REAL = set("initial generated conversion idle service spill radio fallbackJ stored".split())


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def parse(row):
    return {k: (float(v) if k in REAL else int(v)) for k, v in row.items()}


def verify(r):
    require(all(math.isfinite(x) and x >= 0 for x in r.values()), "invalid count")
    require(r["samples"] == r["lost"] + r["collected"] + r["waiting"], "source custody")
    require(r["collected"] == sum(r[k] for k in ("vdes", "satellite", "expired", "pending", "dropped")),
            "gateway conservation")
    media = ("acoustic", "optical", "magnetic")
    require(r["collected"] == sum(r[m+"OK"] for m in media)
            and all(r[m] >= r[m+"OK"] for m in media), "bearer totals")
    failed = .00025*(r["optical"]-r["opticalOK"]) + .00055*(r["magnetic"]-r["magneticOK"])
    require(abs(failed-r["fallbackJ"]) < .00001 and failed <= r["radio"], "failure energy")
    if r["policy"] != 2:
        require(r["optical"] == r["magnetic"] == r["fallbacks"] == 0, "fixed bearer")
    if r["policy"] == 0:
        require(not r["visits"] and not r["service"], "unscheduled maintenance")
        if r["days"] == 365:
            require(r["starts"] and r["powerless"], "scarcity control")
    require(r["visits"] <= r["days"] and r["service"] <= 20*r["visits"] + 1e-6, "visit budget")
    require(r["stops"] - r["starts"] == r["offline"] <= 2048, "power state")
    require(r["hits"] <= min(r["days"], r["alerts"]) and r["alerts"] <= r["vdes"]+r["satellite"], "events")
    require(max(r["fresh"], r["faults"], r["powerless"]) <= 2048*72*r["days"], "site denominator")
    available = r["initial"] + r["generated"] + r["service"]
    used = r["stored"] + r["conversion"] + r["idle"] + r["spill"] + r["radio"] + r["samples"]*.002
    require(abs(available-used) < .0001 and abs(r["conversion"]-.18*r["generated"]) < .0001, "energy")


def native(out, mode):
    subprocess.run([sys.executable, HERE/"native/check.py", "--mode", mode, "--output", out/"native"], check=True)
    with (out/"native/results.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    require([int(r["mac"]) for r in rows] == [0, 1, 2], "native cases")
    for row in rows:
        require(int(row["offered"]) == int(row["delivered"]) == int(row["acknowledged"]) == 6, "native delivery")
        require(0 < float(row["max_delay_s"]) < 900, "native timing")
    return math.floor(900 / float(rows[0]["max_delay_s"]))


def build(out, mode):
    flags = ["-O3"] if mode == "release" else ["-O0", "-g", "-D_GLIBCXX_ASSERTIONS"]
    with (out/"checks.txt").open("w") as log:
        for unit in ["controls", "environment_test", "backhaul_test", "backhaul/codec_test", "study"]:
            exe = out/Path(unit).name
            cmd = ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", *flags, "-I", ROOT/"src", HERE/(unit+".cc")]
            if unit == "backhaul/codec_test":
                # CI builds one simulator mode at a time.
                simulator = "opp_run_dbg" if mode == "debug" else "opp_run"
                executable = shutil.which(simulator)
                require(executable, f"activate the {mode} OMNeT++ environment ({simulator} missing)")
                omnet = Path(executable).resolve().parents[1]
                lib = "ARDORA" if mode == "release" else "ARDORA_dbg"
                cmd += ["-Wno-unused-parameter", "-I", Path(os.environ["INET_ROOT"])/"src", "-I", omnet/"include",
                        "-L", ROOT/"src", "-l"+lib, "-Wl,-rpath,"+str(ROOT/"src")]
            subprocess.run([*cmd, "-o", exe], check=True)
            if unit != "study":
                subprocess.run([exe], check=True, stdout=log)
        subprocess.run([sys.executable, HERE/"rescore_test.py"], check=True, stdout=log)


def study(out, full, jobs, cap, mode):
    days = 365 if full else 3
    first = 900 if full else 899
    looks = [8, 16, 32] if full else [1]
    files = [*HERE.glob("*.cc"), *HERE.glob("*.py"), *(HERE/"environment").glob("*.*"),
             *(HERE/"native").glob("*.*"), *(HERE/"backhaul").glob("*.cc"),
             *(APP/"observatoryvi").glob("*.h"), *(APP/"observatoryvinative").glob("*.cc"),
             *(APP/"observatoryvinative").glob("*.ned"), APP/"observatoryfleet/FleetEnvironment.h",
             APP/"observatoryv/Channel.h", arrivals.MOVING/"staging/mapping.json",
             arrivals.MOVING/"playback/manifest.json", arrivals.MOVING/"playback/links.csv"]
    paths = {str(f.relative_to(ROOT)): digest(f) for f in files if f.is_file() and f.suffix not in (".md", ".log")}
    config = dict(days=days, first=first, looks=looks, cap=cap, mode=mode, sources=paths,
                  native=digest(out/"native/results.csv"), compiler=subprocess.check_output(
                      ["c++", "--version"], text=True).splitlines()[0])
    (out/"manifest.json").write_text(json.dumps(config, indent=2, sort_keys=True)+"\n")

    def simulate(case):
        seed, policy = case
        folder = out/f"{seed}-{policy}"
        folder.mkdir()
        reference = case == (first, 2)
        cmd = [out/"study", str(seed), str(policy), str(days), str(cap), str(int(reference)), folder]
        lines = subprocess.check_output(cmd, text=True).splitlines()
        require(len(lines) == 2, "unexpected simulation output")
        row = parse(next(csv.DictReader(lines)))
        require((row["seed"], row["policy"], row["days"]) == (seed, policy, days), "case identity")
        verify(row)
        scores = rescore.rescore(folder, days, reference)
        require(all(row[k] == v for k, v in scores.items()), f"independent scores disagree for {case}")
        hashes = {p.name: digest(p) for p in folder.glob("*.csv")}
        return row, hashes

    rows, history, hashes = [], [], {}
    start = time.monotonic()
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for n in looks:
            cases = [(s, p) for s in range(first+len(rows)//3, first+n) for p in range(3)]
            for (s, p), (row, receipts) in zip(cases, pool.map(simulate, cases)):
                rows.append(row)
                hashes[f"{s}-{p}"] = receipts
                if p:
                    require(receipts["events.csv"] == hashes[f"{s}-0"]["events.csv"], "unmatched events")
                    require(all(row[k] == rows[-2][k] for k in ("initial", "generated", "faults")), "unmatched forcing")
                print(f"{s}-{p} verified", flush=True)
            with (out/"runs.csv").open("w") as stream:
                writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
                writer.writeheader()
                writer.writerows(rows)
            intervals = rescore.inference(rows) if full else []
            stop = full and rescore.should_stop(intervals)
            history.append(dict(n=n, intervals=intervals, precision=stop))
            (out/"inference.json").write_text(json.dumps(history, indent=2)+"\n")
            (out/"hashes.json").write_text(json.dumps(hashes, sort_keys=True, indent=2)+"\n")
            print(history[-1], flush=True)
            if stop:
                break
    print(f"Simulations and scoring took {time.monotonic()-start:.2f} seconds (worker limit {jobs})")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--mode", choices=["release", "debug"], required=True)
    add_jobs(parser)
    parser.add_argument("--study", action="store_true")
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    arrivals.check()
    cap = native(out, args.mode)
    build(out, args.mode)
    study(out, args.study, args.jobs, cap, args.mode)


if __name__ == "__main__":
    main()
