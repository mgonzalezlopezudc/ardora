#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the frozen design into a new directory. No result discovery by glob."""

import argparse
import concurrent.futures
import csv
import hashlib
import json
import math
import os
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

from path import require
from path import run as path_checks

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

DESIGN = json.loads((HERE / "design.json").read_text())


def save(path, data):
    path.write_text(json.dumps(data, indent=2, sort_keys=True, allow_nan=False) + "\n")


def table(path, rows):
    with path.open("w", newline="") as f:
        writer = csv.DictWriter(f, sorted(set().union(*rows)), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def case(
    name,
    sites=32,
    hours=24,
    trial=0,
    route=0,
    policy="auction-threshold",
    scenario="faults",
    bearer="auto",
    fast=False,
    detailed=False,
    vehicles=2,
):
    owner, sampling = policy.split("-")
    return {
        "name": name,
        "sites": sites,
        "vehicles": vehicles,
        "hours": hours,
        "trial": trial,
        "route": route,
        "policy": owner,
        "sampling": sampling,
        "scenario": scenario,
        "bearer": bearer,
        "fast": fast,
        "detailed": detailed,
    }


def check(p, s):
    require(all(math.isfinite(x) and x >= 0 for x in s.values()), p)
    require(s["active"] == p["sites"] and s["offered"] >= s["active"], p)
    require(s["cells"] == p["sites"] * 3 * p["hours"], p)
    require(s["offered"] == s["delivered"] + s["expired"] + s["pending"], p)
    require(s["sent"] == s["received"] + s["lost"] + s["inflight"], p)
    require(s["tasks"] == math.ceil(p["hours"] / 3) * p["vehicles"] == s["done"] + s["missed"], p)
    require(abs(s["inputJ"] - s["acceptedJ"] - s["conversionJ"] - s["rejectedJ"]) < 0.0001, p)
    require(abs(240000 * p["vehicles"] + s["acceptedJ"] - s["vehicleJ"] - s["remainingJ"]) < 0.0001, p)
    require(s["hits"] <= s["episodes"] and s["fresh"] <= s["observed"] <= s["cells"], p)
    paired = p["name"].startswith(("development-", "holdout-"))
    if not paired:
        require(s["attempts"] and s["travel"], p)
    if not p["fast"]:
        require(s["tx.sample"] == s["attempts"], p)
    if p["scenario"] == "blackout":
        require(not s["delivered"] and s["queueExpiry"] and not s["hits"], p)
    elif not paired:
        require(s["delivered"] and s["tx.receipt"], p)
    if p["scenario"] == "quiet":
        require(not s["episodes"] and not s["false"], p)
    if p["scenario"] == "navLoss":
        require(not s["inputJ"] and s["refused"], p)
    if p["scenario"] == "handover":
        require(s["lost"] and s["tx.vde"] and s["delivered"], p)
    if p["scenario"] == "departure":
        require(s["lost"] and s["tx.induction"], p)
    if p["bearer"] == "vde":
        require(s["tx.vde"] > s["reassembled"] == s["tx.receipt"], p)
    if p["bearer"] == "sat":
        require(s["tx.sat"] == s["tx.downlink"] == s["tx.wired"] == s["tx.receipt"], p)
    if p["name"].startswith("scale"):
        require(all(s[f"{kind}.{i}"] for kind in ("gateway", "dock") for i in range(2)), p)
        if p["hours"] == 720:
            require(s["gauge"] == 30 and s["reassigned"] and s["rosterChanges"], p)
            require(
                all(
                    s["tx." + x]
                    for x in ("vde", "cell", "sat", "downlink", "wired", "optical", "induction", "acoustic")
                ),
                p,
            )


def execute(out, mode, p):
    dest = out / p["name"]
    dest.mkdir()
    cmd = [
        "/usr/bin/time",
        "-o",
        str(dest / "budget"),
        "-f",
        "%e %M",
        "ardora",
        "--" + mode,
        "-u",
        "Cmdenv",
        "-c",
        "Tour",
        "-r",
        "0",
        "--result-dir=" + str(dest),
        "--sim-time-limit=" + str(p["hours"]) + "h",
    ]
    for k, val in p.items():
        if k != "name":
            prefix = "" if k in ("vehicles", "sites") else "manager."
            cmd.append("--*." + prefix + k + "=" + json.dumps(val))
    with (dest / "log").open("w") as f:
        subprocess.run(
            cmd, stdout=f, stderr=subprocess.STDOUT, check=True, cwd=HERE, timeout=DESIGN["budgets"]["seconds"]
        )
    text = (dest / "log").read_text()
    require(
        f"Simulation time limit reached -- at t={3600 * p['hours']}s" in text
        and "Calling finish()" in text
        and "undisposed object" not in text,
        dest,
    )
    sca = (dest / "Tour-#0.sca").read_text()
    require("attr configname Tour\n" in sca and "attr runnumber 0\n" in sca, dest)
    rows = list(csv.reader((dest / "Tour.csv").read_text().splitlines()))
    s = Counter({k: float(v) for k, v in rows})
    require(
        len(s) == len(rows) and s["events"] == int(re.search(r"time limit reached .*event #(\d+)", text)[1]), dest
    )
    check(p, s)
    seconds, rss = map(float, (dest / "budget").read_text().split())
    budget = {"seconds": seconds, "rssKiB": rss, "bytes": sum(f.stat().st_size for f in dest.iterdir())}
    require(all(x <= DESIGN["budgets"][k] for k, x in budget.items()), budget)

    def ratio(a, b):
        return a / b if b else None

    load = s["vehicleJ"] + s["sensorJ"] + s["conversionJ"] + s["rejectedJ"]
    metrics = {
        "recall": ratio(s["hits"], s["episodes"]),
        "delivery": ratio(s["delivered"], s["offered"]),
        "coverage": s["fresh"] / s["cells"],
        "depletion": s["empty"] / p["sites"],
        "rmse": math.sqrt(s["square"] / s["cells"]),
        "perDelivery": ratio(load, s["delivered"]),
        "meanLatency": ratio(s["latency"], s["hits"]),
        "observedRMSE": math.sqrt(s["observedSquare"] / s["observed"]) if s["observed"] else None,
        "alarmsPerDay": s["false"] * 24 / p["hours"],
        "completion": s["done"] / s["tasks"],
    }
    return (p | s | metrics, dict(name=p["name"], **budget))


def campaign(out, mode, jobs, stage, manifest):
    save(out / (stage + ".expected.json"), manifest)
    require(len({p["name"] for p in manifest}) == len(manifest), stage)
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        results = list(pool.map(lambda p: execute(out, mode, p), manifest))
    trials, budgets = zip(*results)
    table(out / (stage + ".csv"), trials)
    table(out / (stage + ".cost.csv"), budgets)
    print(f"{stage} verified {len(results)} runs", flush=True)
    return trials


def blocks(stage, fit):
    design = DESIGN[stage]
    for trial in range(*design["seeds"]):
        for policy in DESIGN["policies"]:
            for fast in (False, True):
                p = case(
                    f"{stage}-{trial}-{policy}-{int(fast)}",
                    design["sites"],
                    design["hours"],
                    trial,
                    design["route"],
                    policy,
                    fast=fast,
                )
                yield p | fit if fast else p


def study(out, mode, jobs):
    scale = DESIGN["scale"]
    campaign(
        out,
        mode,
        jobs,
        "scale",
        [case(f"scale-{n}-{h}", n, h, scale["seed"], vehicles=8) for n in scale["sites"] for h in scale["hours"]],
    )
    spec = DESIGN["fit"]
    training = campaign(
        out,
        mode,
        jobs,
        "fit",
        [case(f"fit-{i}", spec["sites"], spec["hours"], i, spec["route"]) for i in range(*spec["seeds"])],
    )
    total = lambda key: sum(r[key] for r in training)
    fit = {
        "loss": total("erasures") / total("attempts"),
        "delay": total("propagation") / total("attempts"),
        "energy": total("txJ") / (0.5 * total("air")),
        "overhead": (total("service") - total("air")) / total("attempts"),
    }
    save(out / "coefficients.json", fit)
    dev = campaign(out, mode, jobs, "development", list(blocks("development", fit)))
    from intervals import analyse, plan

    plan(out, dev, DESIGN)
    held = campaign(out, mode, jobs, "holdout", list(blocks("holdout", fit)))
    analyse(out, held, DESIGN)


def smoke(out, mode, jobs):
    path_checks(mode, out / "path")
    cases = [
        case(x, scenario=x, detailed=True, vehicles=4 if x == "stall" else 2)
        for x in (
            "nominal",
            "blackout",
            "quiet",
            "departure",
            "handover",
            "interrupt",
            "navLoss",
            "blocked",
            "stall",
        )
    ]
    cases.extend(case(x, bearer=x, scenario="nominal") for x in ("vde", "cell", "sat"))
    cases.extend(
        case(f"{policy}-{seed}", policy=policy, trial=seed, detailed=True)
        for seed in (0, 7)
        for policy in ("fixed-periodic", "central-threshold", "auction-threshold", "auction-energy")
    )
    acts = campaign(out, mode, jobs, "controls", cases)
    require(acts[5]["acceptedJ"] < acts[0]["acceptedJ"], "Interrupted charging")
    require(acts[7]["waits"] and acts[8]["charges"], "Blocked or stalled dock")
    stalled = list(csv.DictReader((out / "stall/Tour.events.csv").read_text().splitlines()))
    (expiry,) = [r for r in stalled if r["event"] == "expiredOccupied"]
    later = [
        r
        for r in stalled
        if r["event"] == "charge" and r["target"] == "0" and float(r["seconds"]) > float(expiry["seconds"])
    ]
    require(later and float(later[0]["seconds"]) - float(expiry["seconds"]) > 400, "Premature berth reuse")
    # A complete deployment with no delivery must survive reduction.
    blackout = Counter({k: float(v) for k, v in csv.reader((out / "blackout/Tour.csv").read_text().splitlines())})
    check(case("holdout-zero"), blackout)
    original = Counter({k: float(v) for k, v in csv.reader((out / "nominal/Tour.csv").read_text().splitlines())})
    for key in ("delivered", "acceptedJ", "sent", "done", "cells"):
        mutated = original.copy()
        mutated[key] += 1
        try:
            check(cases[0], mutated)
        except ValueError:
            continue
        raise ValueError(f"Undetected change in {key}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", choices=("release", "debug"), required=True)
    parser.add_argument("--output", required=True, type=Path)
    add_jobs(parser)
    parser.add_argument("--study", action="store_true")
    a = parser.parse_args()
    out = a.output.resolve()
    out.mkdir(parents=True)
    lib = "libARDORA" + ("_dbg" if a.mode == "debug" else "") + ".so"
    inputs = [
        ROOT / "src" / lib,
        Path(os.environ["INET_ROOT"]) / "src" / lib.replace("ARDORA", "INET"),
        HERE.parent / "coastalchannel/channel-v3.txt",
        HERE.parent / "underwater/coruna/data/depth.csv",
        ROOT / "src/ardora/linklayer/vdes/ter/VdeTerFrameCodec.cc",
        ROOT / "src/ardora/physicallayer/wireless/vdes/VdesPhyMode.cc",
    ]
    inputs.extend(
        f
        for folder in (
            HERE,
            ROOT / "src/ardora/applications/observatoryfleet",
            ROOT / "src/ardora/applications/oceannavigation",
            ROOT / "src/ardora/physicallayer/wireless/coastal",
            ROOT / "src/ardora/linklayer/oceanmac",
        )
        for f in folder.iterdir()
        if f.suffix in (".ned", ".ini", ".py", ".cc", ".h", ".json")
    )
    save(
        out / "inputs.json", {os.path.relpath(f, ROOT): hashlib.sha256(f.read_bytes()).hexdigest() for f in inputs}
    )
    smoke(out, a.mode, a.jobs)
    if a.study:
        study(out, a.mode, a.jobs)


if __name__ == "__main__":
    main()
