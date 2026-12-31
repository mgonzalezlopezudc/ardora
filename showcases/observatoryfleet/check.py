#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run matched fleet deployments and account for every task, record and joule."""
import argparse
from collections import Counter, deque
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import math
from pathlib import Path
import statistics
import subprocess
import sys

HERE = Path(__file__).resolve().parent

sys.path.insert(0, str(HERE.parents[1] / "tests"))
from ardora_jobs import add_jobs

POLICIES = ("Periodic", "Adaptive", "Resilient")
CONTROLS = (*POLICIES, "Healthy", "Blackout", "DeadReckoning", "PeerFix", "Isolated", "LowPower")
SEEDS = range(8)
HORIZON = 30 * 86400


def require(test, error):
    if not test:
        raise ValueError(error)


def front_start(seed, day):
    # Recreate the schedule without advancing a stream based on vehicle events.
    mask = (1 << 64) - 1
    x = (seed * 0x9e3779b97f4a7c15 + 0xbf58476d1ce4e5b9 + day) & mask
    for shift, scale in ((30, 0xbf58476d1ce4e5b9), (27, 0x94d049bb133111eb)):
        x = ((x ^ (x >> shift)) * scale) & mask
    fraction = ((x ^ (x >> 31)) >> 11) / 2**53
    return day * 86400 + 7200 + int(fraction * 64800)


def trace(folder, policy, num):
    jobs, visited, waiting, owner = {}, set(), deque(), None
    with (folder / "missions.csv").open() as stream:
        last_time = 0
        for row in csv.DictReader(stream):
            t = float(row["time"])
            key = int(row["cycle"]), int(row["sector"])
            vehicle = int(row["vehicle"])
            action = row["action"]
            require(last_time <= t < HORIZON, row)
            last_time = t
            if action in ("task", "skipped"):
                cycle, sector = key
                failure = 40 <= cycle < 64 and sector == 1 and policy != "Healthy"
                target = (-1 if policy in POLICIES[:2] else (0, 2, 3)[cycle % 3]) if failure else sector
                require(t == 1800 + cycle * 10800 and key not in jobs and vehicle == target and
                        (action == "skipped") == (vehicle == -1), row)
                jobs[key] = vehicle
            elif action == "join":
                require(key not in visited and jobs[key] == vehicle, row)
                visited.add(key)
                waiting.append((vehicle, key))
            elif action == "grant":
                require(owner is None and waiting.popleft() == (vehicle, key), row)
                owner = vehicle
            elif action == "release":
                require(owner == vehicle, row)
                owner = None
            else:
                raise ValueError(row)
    require(set(jobs) == {(i, j) for i in range(240) for j in range(4)}, folder)
    if policy != "LowPower":
        require(not waiting and owner is None and len(visited) == num("dock", "grants"), folder)


def observe(folder, policy, n, seed):
    sca, = folder.glob("*.sca")
    lines = sca.read_text().splitlines()
    log = (folder / "run.log").read_text()
    require("Simulation time limit reached -- at t=2592000s" in log and "Calling finish()" in log and
            "<!> Warning:" not in log and "undisposed object" not in log, folder)
    require(all(line in lines for line in (f"attr configname {policy}", f"attr runnumber {seed}",
                                           f"attr seedset {seed}", "attr network ObservatoryFleet",
                                           f"par ObservatoryFleet trial {seed}", f"par ObservatoryFleet sites {n//4}")), folder)
    values = {}
    for line in lines:
        if line.startswith("scalar ObservatoryFleet."):
            _, module, key, value = line.split()
            values[module.split(".", 1)[1], key] = float(value)
    num = lambda mod, key: values[mod, key]
    def total(mod, key):
        return sum(num(f"{mod}[{i}]", key) for i in range(2 if mod == "gateway" else 4))

    require(all(math.isfinite(v) for v in values.values()), folder)
    trace(folder, policy, num)
    for i in range(4):
        a, v = f"array[{i}]", f"auv[{i}]"
        require(num(a, "generated") == sum(num(a, k) for k in ("queued", "overflow", "collected")), folder)
        require(abs(num(a, "initialJ") - num(a, "loadJ") - num(a, "remainingJ")) < 1e-5, folder)
        spent = sum(num(v, k) for k in ("propulsionJ", "hotelJ", "listeningJ", "clippedJ"))
        require(abs(num(v, "initialJ") + num(v, "generatedJ") - spent - num(v, "remainingJ")) < 1e-4, v)
        efficiency = .818 if policy == "LowPower" else .865
        require(abs(num(v, "generatedJ") - efficiency * num(v, "suppliedJ")) < 1e-4, v)
        require(num(v, "remainingJ") >= 0 and num(v, "flat") == 0, v)
    missions, missed = total("auv", "missions"), total("auv", "missed")
    require(missions + missed + total("auv", "refused") + total("auv", "pending") +
            num("dock", "skipped") == 960, folder)
    generated, delivered = total("array", "generated"), num("shore", "delivered")
    if policy == "Periodic":
        require((n - total("array", "depleted")) * 240 <= generated <= n * 240, folder)
    collected = total("array", "collected")
    accepted, dropped = total("gateway", "accepted"), total("gateway", "dropped")
    submitted = total("gateway", "radio") + total("gateway", "satellite")
    require(accepted == dropped + submitted and collected == accepted and submitted == delivered, folder)
    if policy in POLICIES[:2]:
        require(missions == 936 and dropped > 0 and total("gateway", "satellite") == 0, folder)
    elif policy == "Healthy":
        require(missions == 960 and total("gateway", "rerouted") == 0, folder)
    elif policy == "Resilient":
        require(missions == 960 and num("dock", "reassigned") == 24 and dropped == 0 and
                total("gateway", "satellite") > 0 and total("gateway", "rerouted") > total("gateway", "satellite"), folder)
    elif policy == "Blackout":
        require(delivered == collected == 0 and total("array", "lostAttempts") > 0, folder)
    elif policy == "LowPower":
        require(total("auv", "refused") > 0, folder)
    elif policy == "PeerFix":
        require(total("auv", "peerFixes") > 0, folder)
    elif policy in ("Isolated", "DeadReckoning"):
        require(total("auv", "peerFixes") == 0 and missed > 0, folder)
    if policy in POLICIES:
        require(total("auv", "squaredError") < 1e-6 and num("dock", "maxQueue") >= 1, folder)
    with (folder / "events.csv").open() as stream:
        episodes = list(csv.DictReader(stream))
    require([int(e["day"]) for e in episodes] == list(range(30)), folder)
    starts, latencies = [], []
    for day, event in enumerate(episodes):
        start, source, latency = int(event["start"]), int(event["source"]), float(event["latency"])
        require(start == front_start(seed, day), event)
        starts.append(start)
        if source >= 0:
            # A warning must have at least one feasible acquisition within
            # this sector's hot interval and the shore freshness window.
            onset = start + source % 4 * 300
            tick = 10800 if policy == "Periodic" else 1200
            first = math.ceil(onset / tick) * tick
            require(source < n and any(0 <= start + latency - t < 10800
                                       for t in range(first, onset + 3600, tick)), event)
            latencies.append(latency)
        else:
            require(source == -1 and latency == -1, event)
    require(len(latencies) == num("shore", "warnings") and num("shore", "scoreCount") == 2160 * n, folder)
    first = [num(f"array[{i}]", "firstDepletion") for i in range(4)]
    energy = total("array", "loadJ") + sum(total("auv", k) for k in ("propulsionJ", "hotelJ", "listeningJ"))
    return dict(policy=policy, stations=n, seed=seed, fronts=hashlib.sha256(str(starts).encode()).hexdigest(),
                generated=generated, queued=total("array", "queued"), overflow=total("array", "overflow"),
                collected=collected, delivered=delivered, dropped=dropped,
                pending_transfer=collected-dropped-delivered, satellite=total("gateway", "satellite"),
                delivery=delivered/generated, detection=len(latencies)/30,
                latency_h=statistics.mean(latencies)/3600 if latencies else None,
                age_h=num("shore", "ageTotal")/delivered/3600 if delivered else None,
                rmse_C=math.sqrt(num("shore", "squaredError")/num("shore", "scoreCount")),
                coverage=num("shore", "covered")/num("shore", "scoreCount"),
                missions=missions, skipped=num("dock", "skipped"), pending_jobs=total("auv", "pending"),
                completion=missions/960, missed=missed, refused=total("auv", "refused"),
                peer_fixes=total("auv", "peerFixes"), depleted=total("array", "depleted"),
                first_depletion_day=min((t/86400 for t in first if t >= 0), default=None),
                load_MJ=energy/1e6, charge_loss_MJ=(total("auv", "suppliedJ")-total("auv", "generatedJ"))/1e6,
                J_per_delivery=energy/delivered if delivered else None)


def run(out, mode, policy, n, repetitions):
    prefix = f"{policy}-{n}"
    command = ["ardora", "--"+mode, "-u", "Cmdenv", "-c", policy, f"--*.sites={n//4}"]
    if repetitions == 1:
        folder = out / f"{prefix}-0"
        folder.mkdir()
        log_path = folder / "run.log"
        command += ["-r", "0", "--seed-set=0", "--*.trial=0", f"--result-dir={folder}"]
    else:
        # Load the network definitions once. Cmdenv builds a fresh network and
        # redirects the simulation log and both CSV traces for each repetition.
        log_path = out / f"{prefix}.log"
        command += [f"--repeat={repetitions}", "--seed-set=${repetition}", "--*.trial=${repetition}",
                    f"--result-dir={out / prefix}-${{repetition}}", "--cmdenv-redirect-output=true",
                    "--cmdenv-output-file=${resultdir}/run.log"]
    with log_path.open("w") as log:
        subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True)
    if repetitions > 1:
        startup = log_path.read_text()
        require("<!> Warning:" not in startup and "undisposed object" not in startup, log_path)
    return [observe(out / f"{prefix}-{seed}", policy, n, seed) for seed in range(repetitions)]


def compare(rows):
    results = []
    for n in (128, 256, 512):
        paired = {(r["seed"], r["policy"]): r for r in rows if r["stations"] == n}
        for a, b in zip(POLICIES, POLICIES[1:]):
            pairs = [(paired[i, a], paired[i, b]) for i in SEEDS]
            require(all(left["fronts"] == right["fronts"] for left, right in pairs), n)
            for key in ("detection", "delivery", "coverage", "age_h", "rmse_C", "completion", "depleted", "J_per_delivery"):
                differences = [right[key] - left[key] for left, right in pairs]
                results.append(dict(stations=n, baseline=a, alternative=b, metric=key,
                                    baseline_mean=statistics.mean(left[key] for left, _ in pairs),
                                    alternative_mean=statistics.mean(right[key] for _, right in pairs),
                                    difference=statistics.mean(differences),
                                    sd=statistics.stdev(differences), minimum=min(differences), maximum=max(differences)))
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("release", "debug"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    add_jobs(parser)
    parser.add_argument("--study", action="store_true")
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True)
    cases = [(p, 512, 0) for p in CONTROLS]
    if args.study:
        cases += [(p, n, i) for n in (128, 256, 512) for i in SEEDS for p in POLICIES if n != 512 or i != 0]
    repetitions = Counter((p, n) for p, n, _ in cases)
    with ThreadPoolExecutor(args.jobs) as executor:
        batches = executor.map(lambda key: run(out, args.mode, *key, repetitions[key]), repetitions)
        by_case = {(r["policy"], r["stations"], r["seed"]): r for batch in batches for r in batch}
    # Keep the published table order and reuse the three 512-station controls.
    rows = [by_case[case] for case in cases]
    controls = {r["policy"]: r for r in rows[:len(CONTROLS)]}
    require(controls["PeerFix"]["missions"] > controls["Isolated"]["missions"], "peer navigation")
    require(controls["Resilient"]["detection"] > controls["Periodic"]["detection"], "no effect of recovery")
    (out / "results.json").write_text(json.dumps(controls, indent=2, allow_nan=False, sort_keys=True)+"\n")
    tables = {"controls": list(controls.values())}
    if args.study:
        trials = [r for r in rows if r["policy"] in POLICIES]
        tables.update(trials=trials, differences=compare(trials))
    for name, table in tables.items():
        with (out / (name+".csv")).open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=table[0], lineterminator="\n")
            writer.writeheader()
            writer.writerows(table)
    print(f"Verified {len(rows)} deployments in {out}")


if __name__ == "__main__":
    main()
