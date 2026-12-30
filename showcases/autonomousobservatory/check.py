#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check the observatory wire records, control loop and battery, then compare age limits."""

import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import math
from pathlib import Path
import random
import statistics
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent

sys.path.insert(0, str(HERE.parents[1] / "tests"))
from ardora_jobs import add_jobs

WIRE = struct.Struct(">BIQQHBBQd")
HORIZON = 90


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def read_results(folder, config, seed):
    scalars = {}
    sca, = folder.glob("*.sca")
    vec, = folder.glob("*.vec")
    rows = sca.read_text().splitlines()
    require("config simtime-resolution ns" in rows, folder)
    attributes = {line.split()[1]: line.split(maxsplit=2)[2] for line in rows if line.startswith("attr ") and
                  line.split()[1] in ("configname", "runnumber", "seedset", "network")}
    require(attributes == dict(configname=config, runnumber="0", seedset=str(seed or 0),
                               network="ardora.showcases.autonomousobservatory.AutonomousObservatory"), attributes)
    with vec.open() as stream:
        require(next(line for line in stream if line.startswith("run ")).strip() ==
                next(line for line in rows if line.startswith("run ")), folder)
    for line in rows:
        if line.startswith("scalar AutonomousObservatory."):
            _, module, key, value = line.split(maxsplit=3)
            if key.startswith('"'):
                continue
            scalars[module.split(".", 1)[1], key] = float(value)
    names = {}
    vectors = defaultdict(list)
    with vec.open() as stream:
        for line in stream:
            fields = line.split()
            if line.startswith("vector "):
                _, number, module, key, _ = fields
                if module in ("AutonomousObservatory.second.app[0]", "AutonomousObservatory.second.energyStorage"):
                    names[number] = key.split(":")[0]
            elif fields and fields[0] in names:
                vectors[names[fields[0]]].append((float(fields[-2]), float(fields[-1])))
    return scalars, vectors


def integral(series, stop):
    require(series[0][0] == 0, "missing initial power")
    return sum((min(stop, end) - start) * power
               for (start, power), (end, _) in zip(series, series[1:] + [(stop, 0)]) if start < stop)


def battery(vectors, watts, efficiency, cap, horizon):
    states = {int(state): t for t, state in vectors["dockState"]}
    target, available, duration, limit = [vectors[k][0][1] for k in (
        "chargeTargetEnergy", "chargeAvailableEnergy", "selectedChargeDuration", "chargeTimeLimit")]
    output = watts * efficiency
    # 7 m clearance via approach, 13 m outbound and 20 m home, all at 2 m/s.
    require(target == 20 * (2 + .2 + .15) + 8 + 25 and limit == cap, (target, limit))
    load = vectors["powerConsumption"]
    generated = vectors["powerGeneration"]
    require(math.isclose(30 - integral(load, states[5]), available, abs_tol=1e-6), available)
    expected = min(cap, (target - available) / (output - .35))
    require(abs(duration - expected) < 2e-9 and abs(states[6] - states[5] - duration) < 2e-9, states)
    require(math.isclose(integral(generated, horizon), duration * output, abs_tol=1e-6), generated)
    for t, residual in vectors["residualEnergyCapacity"]:
        estimate = 30 + integral(generated, t) - integral(load, t)
        require(abs(estimate - residual) < 1e-5 and 0 < residual <= 100, (t, estimate, residual))
    consumption = integral(load, horizon)
    remaining = 30 + duration * output - consumption
    require(remaining > 0 and (12 in states) != (13 in states), states)
    reserve = next((t for t, energy in vectors["residualEnergyCapacity"] if t > states[6] and energy <= 8), None)
    if horizon > HORIZON:
        require(reserve is not None and 30 + duration * output - integral(load, reserve) <= 8.00001, reserve)
    else:
        require(reserve is None, reserve)
    return dict(horizon_s=horizon, reserve_s=reserve, charge_s=duration, generated_J=duration * output, transfer_loss_J=duration * (watts - output),
                load_J=consumption, remaining_J=remaining, returned_s=states.get(12), refused_s=states.get(13))


def observe(folder, config, n, seed, watts, efficiency):
    scalars, vectors = read_results(folder, config, seed)
    energy = battery(vectors, watts, efficiency, 1 if config == "ShortContact" else 5,
                     150 if config == "Reserve" else HORIZON)
    gateway = "second.app[1]"
    ready = config != "MissedSync"
    returned = config != "ShortContact" and watts != 6.6
    require(scalars[gateway, "clockReady"] == ready and scalars[gateway, "returned"] == returned and
            (energy["returned_s"] is not None) == returned, energy)
    events = defaultdict(dict)
    samples = {}
    jitter = random.Random(seed)
    starts = [15 + .04 * i + (jitter.randrange(38000) / 1e6 if seed is not None else 0) for i in range(n)]
    with (folder / f"{config}-0-observations.csv").open() as stream:
        for row in csv.DictReader(stream):
            kind, wire = row["kind"], row["recordHex"]
            if not wire:
                continue
            t = float(row["timeSeconds"])
            require(wire not in events[kind], ("duplicate", kind, wire))
            events[kind][wire] = t
            if kind == "sent":
                version, source, seq, ns, length, sensor, unit, index, value = WIRE.unpack(bytes.fromhex(wire))
                require((version, length, sensor, unit, index) == (1, 18, 1, 1, seq) and
                        source == int(row["origin"]) and abs(ns / 1e9 - t) < 1e-10, row)
                require(1 <= source <= n and abs(t - starts[source-1] - seq * 6) < 1e-9, row)
                expected = 16 - 4 * math.exp(-max(0, t - 18 - .1 * (source - 1)) / .5)
                require(abs(value - expected) < 1e-8, (row, expected))
                samples[wire] = source, seq, t, value
    require(len(samples) == 2 * n and {(s, q) for s, q, _, _ in samples.values()} ==
            {(i+1, j) for i in range(n) for j in (0, 1)}, folder)
    path = ["sent", "ingress0", "egress0", "ingress1", "egress1", "ingress2", "received",
            "ingress3", "egress3", "ingress4", "egress4", "ingress5"]
    for first, second in zip(path, path[1:]):
        require(all(w in events[first] and events[first][w] <= t for w, t in events[second].items()),
                (folder, first, second))
    received = events["received"]
    require(len(received) == scalars["shore.app[0]", "unique"], folder)
    # Completion at the vessel includes the return ACK. A missing ACK need not imply loss at shore.
    ship = {k: int(v) for (module, k), v in scalars.items() if module == "ship.terApp"}
    require(len(events["ingress2"]) == ship["ingress"] == ship["accepted"] ==
            ship["submitted"] + ship["expiredInQueue"], folder)
    require(ship["submitted"] == ship["completedSuccess"] + ship["completedFailure"], folder)
    require(scalars["baseStation.terApp", "handedOff"] == scalars["shoreBridge.app[0]", "submitted"] ==
            len(received) and ship["completedSuccess"] <= len(received), folder)
    require(len(events["ingress1"]) == len(events["egress1"]) + scalars[gateway, "expiredInQueue"], folder)
    # Fresh drops the earlier epoch after return but before the first service slot.
    lifetime = 15 if config == "Fresh" else 35
    expected_queue = [w for w in events["ingress1"] if ready and returned and
                      (config != "Fresh" or samples[w][1] == 1)]
    require(list(events["egress1"]) == expected_queue, folder)
    require(all(t >= 32 and t - samples[w][2] < lifetime for w, t in events["egress1"].items()), folder)
    age = 2 if config == "Stale" else 45
    alarms = [w for w, t in received.items() if samples[w][3] >= 15 and t - samples[w][2] < age]
    for stage in path[-5:]:
        require(list(events[stage]) == alarms[:1], (stage, alarms, folder))
    require(scalars["station[0].app[1]", "packetReceived:count"] == bool(alarms), folder)
    if seed is None:
        count = (n if config == "Fresh" else 2*n) if ready and returned else 0
        require(len(received) == count and len(events["ingress1"]) == 2*n and
                bool(alarms) == (count > 0 and config != "Stale"), folder)
    latest = {}
    ages = []
    for wire, t in received.items():
        source, _, created, value = samples[wire]
        latest[source] = max(latest.get(source, (-1, 0)), (created, value))
        ages.append(t - created)
    acquisition = sum(scalars[f"station[{i}].app[0]", "acquisitionEnergyJ"] for i in range(n))
    require(math.isclose(acquisition, 2*n*.00480816), acquisition)
    # Last observation carried forward, with the known 12 C pre-event baseline for unseen sites.
    mse = statistics.mean((latest.get(i+1, (0, 12))[1] - 16)**2 for i in range(n))
    useful = sum(a < 45 for a in ages)
    return dict(config=config, stations=n, seed=seed, input_W=watts, efficiency=efficiency, **energy,
                offered_sha256=hashlib.sha256(bytes.fromhex("".join(sorted(samples)))).hexdigest(),
                collection_sha256=hashlib.sha256(bytes.fromhex("".join(events["ingress1"]))).hexdigest(),
                vde_expired=ship["expiredInQueue"], vde_failed=ship["completedFailure"],
                vde_confirmed=ship["completedSuccess"], offered=2*n, collected=len(events["ingress1"]), offloaded=len(events["ingress2"]),
                received=len(received), delivery=len(received)/(2*n), coverage=len(latest)/n,
                detection_s=received[alarms[0]] - 18 if alarms else None,
                age_s=statistics.mean(ages) if ages else None, rmse_C=math.sqrt(mse),
                useful=useful, J_per_useful=(energy["load_J"] + acquisition) / useful if useful else None)


def run(out, mode, label, config, n=3, seed=None, power=(29.5, .818)):
    folder = out / label
    folder.mkdir()
    watts, efficiency = power
    flags = [] if power == (29.5, .818) else [f"--*.second.app[0].chargingPower={watts}W * {efficiency}"]
    if seed is not None:
        rng = random.Random(seed)
        sources = " ".join(f"^.station[{i}].app[0]" for i in range(n))
        flags += [f"--seed-set={seed}", f"--*.stations={n}", f'--*.recorder.sourceModules="{sources}"']
        starts = [15000000 + i * 40000 + rng.randrange(38000) for i in range(n)]
        # Supply one expression so no per-site override masks a wildcard on the command line.
        expression = f"{starts[-1]}us"
        for i in reversed(range(n - 1)):
            expression = f"ancestorIndex(1)=={i} ? {starts[i]}us : ({expression})"
        flags.append("--*.station[*].app[0].startTime=" + expression)
    with (folder / "run.log").open("w") as log:
        subprocess.run(["ardora", "--" + mode, "-u", "Cmdenv", "-c", config, "-r", "0",
                        "--result-dir=" + str(folder), *flags], cwd=HERE, stdout=log,
                       stderr=subprocess.STDOUT, check=True)
    log = (folder / "run.log").read_text()
    stop = 150 if config == "Reserve" else HORIZON
    require(f"Simulation time limit reached -- at t={stop}s" in log and "<!> Warning:" not in log, folder)
    return observe(folder, config, n, seed, watts, efficiency)


def compare(rows):
    results = []
    for n in (3, 12, 48):
        indexed = {(r["seed"], r["config"]): r for r in rows if r["stations"] == n}
        pairs = [(indexed[i, "Survey"], indexed[i, "Fresh"]) for i in range(8)]
        for a, b in pairs:
            require(a["offered_sha256"] == b["offered_sha256"] and a["collection_sha256"] == b["collection_sha256"], n)
        for key in ("delivery", "coverage", "rmse_C", "useful", "age_s", "J_per_useful", "detection_s", "alarm"):
            def metric(row):
                return int(row["detection_s"] is not None) if key == "alarm" else row[key]
            left = [metric(a) for a, _ in pairs if metric(a) is not None]
            right = [metric(b) for _, b in pairs if metric(b) is not None]
            values = [(metric(a), metric(b)) for a, b in pairs if None not in (metric(a), metric(b))]
            delta = [b-a for a, b in values]
            # Two-sided Student t critical values at 95%, df = number of complete pairs minus one.
            half = ([0, 0, 12.706, 4.303, 3.182, 2.776, 2.571, 2.447, 2.365][len(delta)]
                    * statistics.stdev(delta) / math.sqrt(len(delta))) if len(delta) >= 2 and key != "alarm" else None
            results.append(dict(stations=n, metric=key, pairs=len(delta),
                                survey_n=len(left), survey=statistics.mean(left) if left else None,
                                fresh_n=len(right), fresh=statistics.mean(right) if right else None,
                                delta=statistics.mean(delta) if delta else None, half_width=half))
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
    with (HERE / "efficiency.csv").open() as stream:
        powers = [(float(r["input_W"]), float(r["efficiency"])) for r in csv.DictReader(stream)]
    cases = [(name, name) for name in ("Survey", "ShortContact", "MissedSync", "Stale", "Fresh", "Reserve")]
    cases += [(f"input-{p[0]}", "Survey", 3, None, p) for p in powers if p != (29.5, .818)]
    if args.study:
        cases += [(f"{config}-{n}-{seed}", config, n, seed) for n in (3, 12, 48)
                  for seed in range(8) for config in ("Survey", "Fresh")]
    with ThreadPoolExecutor(args.jobs) as executor:
        rows = list(executor.map(lambda c: run(out, args.mode, *c), cases))
    (out / "results.json").write_text(json.dumps(rows, indent=2, allow_nan=False) + "\n")
    tables = {"controls": [r for r in rows if r["seed"] is None]}
    if args.study:
        tables.update(trials=[r for r in rows if r["seed"] is not None], comparison=compare(rows))
    for name, table in tables.items():
        with (out / (name + ".csv")).open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=table[0], lineterminator="\n")
            writer.writeheader()
            writer.writerows(table)
    print(f"{len(rows)} runs checked in {out}")


if __name__ == "__main__":
    main()
