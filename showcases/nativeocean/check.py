#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check native ocean radio traces and compare a two-MAC, two-policy matrix."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import math
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent

sys.path.insert(0, str(HERE.parents[1] / "tests"))
from ardora_jobs import add_jobs

PAIRINGS = ("RmacVapr", "RmacEedbr", "UwanVapr", "UwanEedbr")
AUCTIONS = ("Auction", "Offline", "LostAward", "TwoClaims", "StaleCompletion", "LateBid")
INVALID = {
    "OversizeRmac": "header and full candidate list exceed MTU",
    "OversizeUwan": "header and full candidate list exceed MTU",
    "InvalidRmac": "requires group delivery, overhearing and compatible clock discovery",
    "RmacBudget": "setup slots must fit discovery replies and propagation",
    "UwanBudget": "domain cannot accommodate the configured timing",
}
CASES = PAIRINGS + AUCTIONS + tuple(INVALID) + (
    "Forward", "Backward", "Across", "Outside", "Expiry", "Leave", "Rejoin", "Hello", "Guard",
    "LateJoin", "RmacMtu", "UwanMtu", "Relay", "Valley", "Void", "Depleted", "Departed",
    "MovingSink", "RmacOverhear", "Restart", "Suppression", "LastRank", "ExpireInHold",
    "Neighbors31", "Neighbors32", "Neighbors33", "RmacFair", "RmacEnergyFair", "UwanFair",
    "UwanEnergyFair", "QueueExpiry",
)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def execute(case, out, mode):
    folder = out / case
    result = subprocess.run(["ardora", "--" + mode, "-u", "Cmdenv", "-r", "0", "-c", case,
                             "--result-dir=" + str(folder)], cwd=HERE, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    (out / (case + ".log")).write_text(result.stdout)
    if case in INVALID:
        require(result.returncode and INVALID[case] in result.stdout and
                "during network initialization" in result.stdout, case + " wrong rejection")
    else:
        require(not result.returncode and "Simulation time limit reached" in result.stdout and
                "Calling finish() at end of Run #0" in result.stdout, case + " failed")
    print(case, flush=True)


def run(out, mode, jobs):
    out.mkdir(parents=True, exist_ok=False)
    flags = ["-O2", "-DNDEBUG"] if mode == "release" else ["-O0", "-g"]
    with tempfile.TemporaryDirectory() as directory:
        binary = Path(directory) / "policy"
        subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", *flags, "-I",
                        HERE.parents[1] / "src", HERE / "policy_test.cc", "-o", binary], check=True)
        subprocess.run([binary], check=True)
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        list(pool.map(lambda case: execute(case, out, mode), CASES))

def radio_energy(folder, horizon):
    vector, = folder.glob("*.vec")
    states = {}
    for line in vector.read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector" and fields[2].endswith(".radio.energyConsumer") and fields[3] == "powerConsumption:vector":
            states[fields[1]] = None
        elif fields[0] in states:
            t, watts = map(float, fields[2:])
            previous = states[fields[0]]
            start, old, total = previous or (0, 0, 0)
            require(start <= t <= horizon and (previous or not t) and math.isfinite(watts) and watts >= 0, line)
            states[fields[0]] = (t, watts, total + (t - start) * old)
    require(len(states) == 2 and all(states.values()), "missing radio power")
    return sum(total + watts * (horizon - t) for t, watts, total in states.values())


def verify_payloads(case, log):
    arrivals = re.findall(r"^OCEAN received (\d+) (\d+) (\w+)$", log, re.M)
    expected = [(1, 512, 1)]
    if case in AUCTIONS or case.startswith("Neighbors") or case in {
            "Expiry", "Void", "Depleted", "Departed", "ExpireInHold", "QueueExpiry"}:
        expected = []
    elif case in {"Valley", "Relay", "MovingSink"}:
        expected = [(2, 512, 1)]
    elif case == "Suppression":
        expected = [(3, 512, 1)]
    elif case == "LastRank":
        expected = [(9, 512, 1)]
    elif case in {"Rejoin", "Restart"}:
        expected.append((1, 512, 3 if case == "Rejoin" else 2))
    elif case.endswith("Fair"):
        expected.append((1, 510, 1))
    require(len(arrivals) == len(expected), case + " receipt count")
    for (peer, stamp, body), (sink, source, sequence) in zip(arrivals, expected):
        golden = struct.pack(">BBBBIIIQiII", 2, 1, 1, 1, source, 1, sequence, 10**9, 15000, 1, 1)
        if case.endswith("Mtu"):
            golden += b"\xab" * 176
        require(int(peer) == sink and int(stamp) > 0 and bytes.fromhex(body) == golden, case + " payload or sink")
    return [int(stamp) for _, stamp, _ in arrivals]


def auction(case, log, scalars):
    owner = 2 if case in {"Offline", "LostAward", "LateBid", "StaleCompletion"} else 1
    epoch = 2 if case in {"StaleCompletion", "LostAward"} else 1
    rows = [line.split()[2:] for line in log.splitlines() if line.startswith("AUCTION bid ")]
    first = 2 if case in {"Offline", "LateBid"} else 1
    require([int(row[0]) for row in rows] == list(range(first, 9)), case + " roster")
    for row in rows:
        vehicle, age, travel, reserve, window, error, wait, cost = map(float, row)
        require(age == 120 and travel == 2.5 * vehicle and window == 150 and wait == 20 and 0 < error < 1, row)
        expected = travel + 1 + 100 * error - 0.001 * reserve - 1.2
        require((vehicle == 8 and reserve == 12000 and cost == math.inf) or
                (vehicle != 8 and reserve == 60000 and abs(cost - expected) < 1e-8), row)
    decisions = re.findall(r"^AUCTION decision (\d+) (\d+) (\d+) (\d+) ", log, re.M)
    valid = [tuple(map(int, row[:3])) for row in decisions if row[3] == "1"]
    expected = [(4, owner, epoch), (5, owner, epoch)]
    if case == "StaleCompletion":
        expected.insert(0, (4, 1, 1))
    require(valid == expected, case + " accepted task identities")
    denied = [tuple(map(int, row[:3])) for row in decisions if row[3] == "0"]
    require(denied == {"StaleCompletion": [(5, 1, 1)], "TwoClaims": [(4, 2, 1), (5, 2, 1)]}.get(case, []), case)
    require(("AUCTION lost 1 1" in log) == (case == "LostAward"), case)
    require(scalars["0.auction.late"] == int(case == "LateBid") and scalars["0.auction.owner"] == owner and
            scalars["0.auction.version"] == epoch and scalars["0.auction.done"] == 1, case)
    groups = len(re.findall(r"^OCEAN tx \d+ 7 ", log, re.M))
    require(groups == len(re.findall(r"^AUCTION send ", log, re.M)), case + " unsent control")
    return dict(owner=owner, epoch=epoch, bids=len(rows), denied=len(denied), frames=groups)


def validate(case, folder, log):
    if case in INVALID:
        require(INVALID[case] in log, case)
        return {"rejection": INVALID[case]}
    sca, = folder.glob("*.sca")
    text = sca.read_text()
    require("attr configname " + case + "\n" in text and "attr runnumber 0\n" in text and
            "attr seedset 0\n" in text, case + " run identity")
    scalars = {f"{i}.{path}.{name}": float(value) for i, path, name, value in re.findall(
        r"^scalar NativeOcean\.peer\[(\d+)\]\.(route|auction|probe|wlan\[0\]\.mac) (\w+) (\S+)", text, re.M)}
    arrivals = verify_payloads(case, log)
    data = [(int(src), int(t), int(size)) for src, t, size in re.findall(r"^OCEAN tx (\d+) 2 (\d+) (\d+)", log, re.M)]
    require(sum(v for k, v in scalars.items() if k.endswith(".route.delivered")) == len(arrivals), case)
    result = dict(arrivalNs=arrivals, data=data)
    mac = "0.wlan[0].mac."
    if case in AUCTIONS:
        result.update(auction(case, log, scalars))
    elif case in PAIRINGS:
        require(len(data) == 1 and data[0][2] == 88 and scalars["0.route.updates"] >= 1, case)
        fits = re.findall(r"^OCEAN fit 512 (\d+) (\d+) (\S+)$", log, re.M)
        require("OCEAN neighbor 512 511 60 1 " in log and fits and
                int(fits[0][0]) < data[0][1] < int(fits[0][1]) and
                abs(float(fits[0][2]) + 20) < .01, case + " missing fit or bad compensation")
        require(("OCEAN feedback 512 1 0 1 1" in log) == case.endswith("Eedbr"), case)
        if case.startswith("Rmac"):
            frames = re.findall(r"^RMAC tx \d+ \S+ (\S+) ", log, re.M)
            require(frames.count("DATA") == 1 and scalars[mac + "confirmed"] == 1, case)
            control = sum(.05 if f == "GROUP" else .01 for f in frames if f != "DATA")
            result["retries"] = frames.count("REV") - 1
            require(arrivals[0] == data[0][1] + 110000000, case)
        else:
            frames = re.findall(r"^UWAN tx \d+ \S+ \d+ (\d+)", log, re.M)
            require(set(frames) == {"48939394"} and arrivals[0] == data[0][1] + 108939394, case)
            control = (len(frames) - 1) * .048939394
            result["retries"] = 0
        result.update(radioJ=radio_energy(folder, 35), controlSeconds=control)
    elif case.endswith("Fair"):
        require({src for src, t, size in data} == {512, 510} and scalars["0.probe.offers"] == 1 and
                scalars["2.probe.offers"] == 1, case)
        identities = [struct.unpack_from(">III", bytes.fromhex(body), 4)
                      for body in re.findall(r"^OCEAN received 1 \d+ (\w+)$", log, re.M)]
        counts = [sum(source == i for source, _, _ in set(identities)) for i in (512, 510)]
        result["jain"] = sum(counts) ** 2 / (len(counts) * sum(v * v for v in counts))
        require(result["jain"] == 1, case + " unequal delivery counts")
    elif case.endswith("Mtu"):
        require(len(data) == 1 and data[0][2] == 264, case)
    elif case in {"Forward", "Backward", "Across", "Outside", "Expiry"}:
        targets = re.findall(r"^RMAC target (\d+) (\d+) (\d+)", log, re.M)
        require(targets and int(targets[0][0]) < 23400000000 and int(targets[0][1]) == 23500000000, case)
        require(len(data) == int(case != "Expiry") and scalars[mac + "confirmed"] == len(data), case)
        cancelled = int(case in {"Expiry", "Outside"})
        require(scalars[mac + "cancelled"] == scalars["1.wlan[0].mac.emptySlots"] == cancelled, case)
        if case == "Expiry":
            expiry = int(re.search(r"^OCEAN fit 512 \d+ (\d+) ", log, re.M)[1])
            require(int(targets[0][0]) < expiry < int(targets[0][1]) and "expired-fit" in log and
                    scalars["0.route.updates"] >= 2, case)
        elif case == "Outside":
            require(len(targets) == 2 and "RMAC cancel 23400000000 window" in log and
                    "RMAC renegotiate 1 2" in log and data[0][1] > 23502000000, case)
        else:
            delta = data[0][1] - 23500000000
            require({"Forward": -2000000 <= delta < -900000, "Backward": 900000 < delta <= 2000000,
                     "Across": delta == -1000000}[case], case)
    elif case in {"Leave", "Rejoin"}:
        require("OCEAN rejected 512 2 " in log and scalars[mac + "refreshes"] == (2 if case == "Rejoin" else 1), case)
        require(scalars[mac + "schedules"] == int(case == "Rejoin"), case)
    elif case == "Hello":
        require(scalars[mac + "missed"] == scalars[mac + "helloReceived"] == 1, case)
    elif case == "Guard":
        require(scalars[mac + "rescheduled"] == 1, case)
    elif case == "LateJoin":
        require(scalars["1.wlan[0].mac.helloReceived"] == 1, case)
    elif case in {"Void", "Depleted", "Departed", "QueueExpiry"}:
        require(not data and scalars["0.route.rejected"] == 1, case)
        if case == "QueueExpiry":
            require("RMAC target " in log and " ACK-REV " in log and scalars["1.wlan[0].mac.emptySlots"] == 1, case)
        else:
            observed = re.findall(r"^OCEAN neighbor 512 511 (\S+) (\S+) (\S+)$", log, re.M)
            require(observed, case)
            if case == "Depleted":
                require(observed[0][1] == "1" and ("60", "0", "13") in observed, case)
            if case == "Departed":
                require(float(observed[-1][2]) + 18 < 54 and "OCEAN rejected 512 1 54" in log, case)
            if case == "Void":
                require(observed[0][0] == "120", case)
    elif case == "RmacOverhear":
        require(scalars["2.wlan[0].mac.overheard"] == 1, case)
    elif case in {"Relay", "Valley", "MovingSink"}:
        require([src for src, t, size in data] == [512, 511], case)
        if case == "MovingSink":
            require("OCEAN neighbor 511 510 12 " in log and arrivals[0] - data[1][1] > 108939394, case)
        if case == "Valley":
            require("OCEAN neighbor 512 511 120 1" in log, case)
    elif case == "Restart":
        require(re.findall(r"^OCEAN feedback 512 (\d+) 0 1 1$", log, re.M) == ["1", "2"], case)
        require(log.index("t=21.25  on scenario-event") < log.index("OCEAN feedback 512 1"), case)
    elif case == "Suppression":
        require(scalars["2.route.suppressed"] == 1 and "OCEAN hold 510 1 2" in log and len(data) == 2, case)
    elif case in {"LastRank", "ExpireInHold"}:
        require("OCEAN eligible 512 8 8" in log and data[0][2] == 112 and
                re.findall("^OCEAN hold .+$", log, re.M) == ["OCEAN hold 510 6 64"], case)
        require(("OCEAN rejected 510 1 " in log) == (case == "ExpireInHold"), case)
    elif case.startswith("Neighbors"):
        count = int(case[-2:])
        require(len(set(re.findall(r"^OCEAN neighbor 512 (\d+) ", log, re.M))) == count, case)
        require(scalars["0.route.neighbors"] == min(count, 32), case)
    else:
        raise ValueError("unverified case " + case)
    return result


def summarize(out, mode):
    results = {case: validate(case, out / case, (out / (case + ".log")).read_text()) for case in CASES}
    altered = (out / "RmacVapr.log").read_text().replace("0201010100000200", "0201010100000201")
    try:
        verify_payloads("RmacVapr", altered)
    except ValueError:
        pass
    else:
        raise ValueError("identity mutation undetected")
    summary = dict(mode=mode, simulations_run=len(results), rejected_at_setup=len(INVALID),
                   mutation="detected", cases=results)
    (out / "results.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(f"Native ocean checks passed in {mode} mode, {len(results)} cases")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", choices=("release", "debug"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    add_jobs(parser)
    args = parser.parse_args()
    output = args.output.resolve()
    run(output, args.mode, args.jobs)
    summarize(output, args.mode)
