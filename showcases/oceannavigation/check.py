#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check navigation against prescribed motion and independently replay report decisions."""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re
import statistics
import subprocess

HERE = Path(__file__).resolve().parent
CASES = ("Exact", "Noisy", "ClockOffset", "ClockDrift", "Compensated", "Ambiguous", "Inertial",
         "MotionDepth", "Outage", "Recovery", "NoCurrent", "Hidden", "Uncertain")


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def check(name, path):
    scalar, = path.glob("*.sca")
    text = scalar.read_text()
    for attr, value in (("configname", name), ("runnumber", 0), ("seedset", 51)):
        require(f"attr {attr} {value}\n" in text, (name, attr))
    data = {(node, metric): int(value) for node, metric, value in re.findall(
        r"^scalar OceanNavigation\.(vehicle|partner)\.app\[0\] (fixes|submitted|received|malformed) (\d+)$", text, re.M)}
    log = (path / "run.log").read_text()
    require("Simulation time limit reached -- at t=32.1s" in log and "undisposed object" not in log, name)
    records = [line.split() for line in log.splitlines() if line.startswith(("SCORE ", "MOTION ", "RANGE ", "SHARE "))]
    scores, motion, ranges, reports = ([r[1:] for r in records if r[0] == k] for k in ("SCORE", "MOTION", "RANGE", "SHARE"))
    require(len(scores) == len(motion) == 128 and len(ranges) > 120, name)
    lost = name in ("Outage", "Recovery", "NoCurrent")
    require(any(r[3] == "0" for r in ranges) == lost, name)
    anchors = [(0, 0, 5), (25, 0, 5), (0, 25, 5), (25, 25, 5)]
    if name == "Ambiguous":
        anchors = [(25*i, 0, 5) for i in range(4)]
    for i, (t, a, stamp, valid, raw, measured, sigma) in enumerate(ranges):
        require(int(a) == i % 4 and float(stamp) < float(t) and float(sigma) > 0, (name, i))
        if valid == "1":
            expected = math.dist((5 + .25*float(stamp), 8, 12), anchors[int(a)])
            limit = {"ClockDrift": .15, "Compensated": .001, "Ambiguous": .0001}.get(name, .00002)
            require(abs(float(raw)-expected) < limit, (name, i, expected, raw))
    horizontal, vertical, errors, cover = [], [], [], []
    histogram = Counter()
    seen = {}
    false = available = 0
    restored = None
    for i, (row, sample) in enumerate(zip(scores, motion), 1):
        t = float(row[0])
        stamp, lock, depth = map(float, sample[:3])
        require(math.isclose(stamp, .25*i) and math.isclose(t, stamp + .02), name)
        require(bool(lock) == (not lost or not 40 <= i < 96), name)
        require(bool(depth) == (not lost or i != 60), name)
        p, sigma, truth = (tuple(map(float, r)) for r in (row[1:4], row[4:7], row[10:13]))
        require(math.dist(truth, (5+.25*t+10*(name == "Hidden"), 8, 12)) < 1e-9, name)
        err = math.dist(p, truth)
        horizontal.append(math.dist(p[:2], truth[:2]))
        vertical.append(abs(p[2] - truth[2]))
        errors.append(err)
        cover.append(all(abs(a-b) <= 2.4*s+1e-10 for a, b, s in zip(p, truth, sigma)))
        age, result = float(row[8]), row[9]
        histogram[result] += 1
        capture = math.dist(truth, (13, 8, 12)) <= 3
        require(int(row[13]) == capture, name)
        if result == "clear":
            false += not capture
            require(age*.3 <= 1 and 2.4*math.hypot(*sigma) <= 1 and math.dist(p, (13, 8, 12)) <= 1, name)
        if result != "geometry" and age <= 5:
            available += 1
            if name == "Recovery" and t >= 24 and restored is None:
                restored = t - 24
        if result != "geometry":
            seen.setdefault(round(t - age, 7), (p[0], sigma[0]**2))
    fixes = data["vehicle", "fixes"]
    require(data["vehicle", "malformed"] == data["partner", "malformed"] == 0, name)
    require(fixes == data["partner", "submitted"] == data["vehicle", "received"], name)
    require(data["vehicle", "submitted"] == data["partner", "received"] == fixes + 2*(fixes > 0), name)
    require((fixes == 0) == (name in ("Inertial", "MotionDepth", "Ambiguous")), name)
    counts = Counter(r[5] for r in reports)
    require(counts == Counter(accepted=fixes, echo=fixes, repeated=int(fixes > 0), stale=int(fixes > 0)), name)
    seq = 0
    for t, dest, origin, number, stamp, state, x, var in reports:
        require(origin == "1" and (dest == "1") == (state == "echo"), name)
        require((float(t)-float(stamp) > 5) == (state == "stale"), name)
        require(math.dist((float(x), float(var)), seen[round(float(stamp), 7)]) < 1e-10, name)
        if state == "accepted":
            require(int(number) > seq, name)
            seq = int(number)
    require((name == "Hidden" and false > 0) or (name != "Hidden" and false == 0), name)
    if name in ("Exact", "ClockOffset"):
        require(max(errors) < 1e-5 and histogram["clear"] > 0, name)
    if name == "Ambiguous":
        require(histogram["geometry"] == 128, name)
    if name == "Recovery":
        require(restored is not None and 0 < restored < 2 and histogram["clear"] > 0, name)
    if name == "Outage":
        require(histogram["age"] > 60 and not histogram["clear"], name)
    if name == "Uncertain":
        require(histogram["uncertainty"] > 100 and not histogram["clear"], name)
    summary = dict(fixes=fixes, accepted=counts["accepted"], clearance=dict(histogram),
                   falseClearances=false, coverage=statistics.mean(cover), availability=available/len(errors),
                   meanHorizontalM=statistics.mean(horizontal), meanVerticalM=statistics.mean(vertical),
                   p95M=sorted(errors)[math.ceil(.95*len(errors))-1], maximumM=max(errors), recoveryS=restored)
    return summary, scores


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("release", "debug"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    flags = ["-O2", "-DNDEBUG"] if args.mode == "release" else ["-O0", "-g"]
    subprocess.run(["c++", "-std=c++17", *flags, "-I", HERE.parents[1]/"src", HERE/"geometry.cpp",
                    "-o", out/"geometry"], check=True)
    subprocess.run([out/"geometry"], check=True)
    results, traces = {}, {}
    for case in CASES:
        folder = out / case
        folder.mkdir()
        with (folder/"run.log").open("w") as stream:
            subprocess.run(["ardora", "--"+args.mode, "-u", "Cmdenv", "-c", case, "-r", "0", f"--result-dir={folder}"],
                           stdout=stream, stderr=subprocess.STDOUT, cwd=HERE, check=True)
        results[case], traces[case] = check(case, folder)
    require([r[:10] for r in traces["Noisy"]] == [r[:10] for r in traces["Hidden"]], "truth leaked")
    require(results["ClockDrift"]["maximumM"] > .05 and results["Compensated"]["maximumM"] < .001, "clock")
    require(results["Outage"]["p95M"] > 1 > results["NoCurrent"]["p95M"], "drift")
    require(results["Inertial"]["p95M"] > 1 > results["MotionDepth"]["p95M"], "DVL")
    # Prove both the geometric oracle and the docking checks reject changed evidence.
    original = (out/"Exact"/"run.log").read_text()
    mutated = out/"mutations"
    mutated.mkdir()
    scalar, = (out/"Exact").glob("*.sca")
    (mutated/scalar.name).write_bytes(scalar.read_bytes())
    for tag, index, value in (("RANGE", 5, "12.5"), ("SCORE", 10, "clear")):
        line = next(r for r in original.splitlines() if r.startswith(tag+" "))
        fields = line.split()
        fields[index] = value
        (mutated/"run.log").write_text(original.replace(line, " ".join(fields), 1))
        try:
            check("Exact", mutated)
        except ValueError:
            continue
        raise RuntimeError(f"Missed altered {tag}")
    (out/"results.json").write_text(json.dumps(results, indent=2, sort_keys=True, allow_nan=False)+"\n")
    print(f"{len(results)} navigation cases passed in {args.mode}")


if __name__ == "__main__":
    main()
