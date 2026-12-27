# SPDX-License-Identifier: LGPL-3.0-or-later
"""Controlled device, holdout and array trials using the Living Ocean network."""

import argparse
import csv
from datetime import datetime, timedelta, timezone
import hashlib
import json
import math
from pathlib import Path
import statistics
import subprocess

import numpy as np

from check import HERE, NS, RECORD, STATIONS, close, energy, load, require
from field import interpolate


def holdout():
    path = HERE / "halfmoon.csv"
    require(hashlib.sha256(path.read_bytes()).hexdigest() ==
            "736a54df65c55f4d4f931bb6efcc217614f66c1331e123068ab180d0ecdd0b11", "Unexpected station extract")
    first = datetime(2026, 12, 1, tzinfo=timezone.utc)
    with path.open() as stream:
        values = {int((datetime.fromisoformat(r["utc"]) - first).total_seconds()): float(r["waterTemperatureC"])
                  for r in csv.DictReader(stream)}
    axes = [np.arange(0, 192*3600, 7200), *[np.array([0])] * 3]
    anchors = np.array([values[t] for t in axes[0]]).reshape(-1, 1, 1, 1)
    linear, previous = [], []
    for t in range(3600, 191*3600, 7200):
        prediction = interpolate(axes, anchors, (t, 0, 0, 0))
        linear.append(abs(prediction - values[t]))
        previous.append(abs(values[t-3600] - values[t]))
    require(len(linear) >= 60 and statistics.mean(linear) <= 0.15, "Holdout MAE above target")
    return dict(pairs=len(linear), linearMaeC=statistics.mean(linear), persistenceMaeC=statistics.mean(previous),
                maxErrorC=max(linear))


def run(root, mode, case, label=None, overrides=(), horizon=45, seed=0):
    out = root / (label or case)
    out.mkdir()
    print(out.name, flush=True)
    command = ["ardora", "--" + mode, "-u", "Cmdenv", "-f", "pilots.ini", "-c", case, "-r", "0",
               f"--result-dir={out}", f"--seed-set={seed}", *overrides]
    (out / "command.json").write_text(json.dumps(command, indent=2))
    with (out / "run.log").open("w") as log:
        subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True)
    attributes = next(out.glob("*.sca")).read_text().splitlines()
    for expected in (f"attr configname {case}", "attr runnumber 0", f"attr seedset {seed}"):
        require(expected in attributes, (out, expected))
    return load(out, horizon)


def array(root, mode, count, slots):
    # Keep one offer every 16 s even when two stations share a slot.
    options = [f"--*.stations={count}", '--*.recorder.sourceModules="' +
               " ".join(f"^.sensor[{i}].app[0]" for i in range(count)) + '"']
    for i in range(count):
        options.extend([f'--*.sensor[{i}].app[0].localAddress="sensor[{i}]%wlan0"',
                        f'--*.sensor[{i}].app[0].sourceId={i+1}',
                        f'--*.sensor[{i}].mobility.initialX={i}m',
                        f'--*.sensor[{i}].wlan[0].mac.assignedSlot={i%slots}'])
    s, vectors, events = run(root, mode, "Array", f"Array{count}x{slots}", options, 64)
    expected = {RECORD.pack(1, i+1, n, n*16*NS, 18, 1, 1, n, 16 if 16*n >= 10+i else 12)
                for n in range(4) for i in range(count)}
    require(events["sent"].keys() == expected, "Array offers differ")
    accepted = events["received"]
    require(accepted.keys() == events["ingress0"].keys() == events["egress0"].keys()
            and accepted.keys() <= expected and s["buoy.app[0]", "queued"] == 0, "Inconsistent relay")
    for i in range(count):
        states = vectors[f"sensor[{i}].wlan[0].radio", "transmissionState"]
        frames = [(t, states[j+1][0]) for j, (t, state) in enumerate(states) if state == 2]
        require(len(frames) == 4, (i, frames))
        for n, (start, end) in enumerate(frames):
            close(start, 16*n + .01 + .25*(i % slots))
            close(end, start + .1832)
    # For a pair of overlapping signals the receiver attempts one frame.
    # Check the failed attempt, since a disconnected receiver also delivers none.
    mac = "buoy.wlan[0].mac"
    require(s[mac, "rcvdPkFromLl:count"] == 4*slots, "Missing radio attempts")
    require(s[mac, "packetDropIncorrectlyReceived:count"] == (0 if count == slots else 4*slots),
            "Unexpected reception failures")
    require(s[mac, "passedUpPk:count"] == len(accepted) == (len(expected) if count == slots else 0),
            "Slot control")
    return dict(offered=len(expected), delivered=len(accepted),
                sources=len({RECORD.unpack(w)[1] for w in accepted}))


def devices(root, mode):
    totals = []
    for name in ("DeviceLow", "DeviceHigh"):
        s, v, events = run(root, mode, name)
        require(len(events["sent"]) == 123 and events["sent"].keys() == events["received"].keys(), name)
        for k in STATIONS:
            sensor = f"sensor[{k-1}].app[0]"
            close(s[sensor, "acquisitionEnergyJ"], 41*0.371e-6*3600*3.6)
            for expected, (t, value) in enumerate(v[sensor, "measurement"]):
                close(t, expected)
                target = 16 - 4*math.exp(-max(t-10*k, 0)/0.5)
                require(abs(value - target) <= 1e-9, (name, sensor, t, value))
            require(len(v[sensor, "measurement"]) == 41, sensor)
        totals.append(energy(v, 45))
    require(abs(totals[1]-totals[0] - 123*0.1832*40) < 1e-6, totals)
    return dict(lowJ=totals[0], highJ=totals[1], sampleJ=0.371e-6*3600*3.6)


def quantities(root, mode):
    results = {}
    for case, unit, low in [("Salinity", 3, 34), ("Chlorophyll", 4, 1.5), ("WrongPort", 4, 1.5)]:
        s, _, e = run(root, mode, case)
        expected = {RECORD.pack(1, k, t, t*NS, 18, 1, unit, t, low + (t >= k*10))
                    for k in STATIONS for t in range(41)}
        require(e["sent"].keys() == expected == e["ingress0"].keys() == e["egress0"].keys(), case)
        require(e["received"].keys() == (set() if case == "WrongPort" else expected), case)
        require(s["shore.app[0]", "malformed"] == (123 if case == "WrongPort" else 0), case)
        results[case] = len(e["received"])
    return results


def noise(root, mode):
    results = []
    for seed in range(4):
        _, v, _ = run(root, mode, "Noise", f"Noise{seed}", horizon=201, seed=seed)
        readings = [x-12 for k in STATIONS for _, x in v[f"sensor[{k-1}].app[0]", "measurement"]]
        mean, sigma = statistics.mean(readings), statistics.stdev(readings)
        require(len(readings) == 600 and abs(mean) < .052 and abs(sigma-.25) < .04, (seed, mean, sigma))
        results.append([mean, sigma])
    require(len(set(map(tuple, results))) == len(results), "Noise seed reuse")
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    args = parser.parse_args()
    directory = args.output.resolve()
    directory.mkdir(parents=True)
    report = {"holdout": holdout()}
    for n, slots in [(12, 12), (48, 48), (48, 24)]:
        report[f"array{n}x{slots}"] = array(directory, args.mode, n, slots)
    for check in (devices, quantities, noise):
        report[check.__name__] = check(directory, args.mode)
    (directory / "results.json").write_text(json.dumps(report, indent=2) + "\n")
