#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run deterministic acoustic trials and compare packet times, state and identities."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from math import dist
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests"))
from ardora_jobs import add_jobs


CASES = """
    EqualSteps LongWait Receding Superseded MovingPair MovingGuard Departing Rediscover
    Perfect Free Fit ExactSkew AsymmetricExact Expire Refresh Restart
    Far Near Collision Separate Fixed Adaptive Clear Lost Early Boundary Late
    Recovery Removed Shortcut Stale Flood Depth
    Silence Event Traffic Overlap Unaligned Short Blank BlankBefore BlankAt BlankAfter Locate Missing ExpiredSurvey Ambiguous OtherBand
""".split()
INVALID = {
    "Fit": ("window=0s", "Invalid clock, arrival or hydrophone parameters"),
    "Clear": ("minHandshake=201ms", "Invalid distance access timing or target"),
    "Recovery": ("depthMm=-1", "Invalid depth or discovery timing"),
}
NS = 1_000_000_000


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def near(value, expected, tolerance, reason):
    require(abs(value - expected) <= tolerance, f"{reason}: {value} vs {expected}")


def run(directory, mode, case):
    command = ["ardora", "--" + mode, "-u", "Cmdenv", "-c", case, "-r", "0",
               "--result-dir=" + str(directory / case)]
    with (directory / (case + ".log")).open("w") as log:
        subprocess.run(command, cwd=Path(__file__).parent, check=True, stdout=log, stderr=subprocess.STDOUT)


def invalid(directory, mode, case):
    option, reason = INVALID[case]
    command = ["ardora", "--" + mode, "-u", "Cmdenv", "-c", case, "-r", "0",
               "--*.peer[1].app[0]." + option, "--result-dir=" + str(directory / ("invalid-" + case))]
    result = subprocess.run(command, cwd=Path(__file__).parent, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    (directory / ("invalid-" + case + ".log")).write_text(result.stdout)
    require(result.returncode != 0 and reason in result.stdout, "expected rejection in " + case)


def ns(value):
    return round(float(value) * NS)


class Trial:
    def __init__(self, path, case):
        log = (path / (case + ".log")).read_text()
        require("Simulation time limit reached" in log and "Calling finish()" in log, case)
        self.events = [line.split()[1:] for line in log.splitlines() if line.startswith("OCEAN ")]
        sca, = (path / case).glob("*.sca")
        vec, = (path / case).glob("*.vec")
        scalars = sca.read_text()
        vectors = vec.read_text()
        require(f"attr configname {case}\n" in scalars, f"wrong scenario for {case}")
        require(scalars.splitlines()[1] == vectors.splitlines()[1], f"{case} run id mismatch")
        self.metrics = {(int(peer) + 1, name): float(value)
                        for peer, name, value in re.findall(
                            r"^scalar OceanAccess\.peer\[(\d+)\]\.app\[0\] (\w+) (\S+)", scalars, re.M)}
        vector_ids = {index: int(peer) + 1 for index, peer in re.findall(
            r"^vector (\d+) OceanAccess\.peer\[(\d+)\].* transmissionState:vector ", vectors, re.M)}
        self.starts = sorted((ns(time), vector_ids[idx]) for idx, time in re.findall(
            r"^(\d+)\s+\d+\s+([.\d]+)\s+2$", vectors, re.M) if idx in vector_ids)
        if case not in ("Flood", "Depth"):
            submitted = sorted((t, peer) for t, peer, *_ in self.frames("tx"))
            require(self.starts == submitted, f"{case} submissions vs modem {submitted} {self.starts}")
            ends = sorted((ns(time), vector_ids[idx]) for idx, time in re.findall(
                r"^(\d+)\s+\d+\s+([.\d]+)\s+0$", vectors, re.M) if idx in vector_ids and ns(time) > 0)

            def duration(peer, kind):
                if kind == 5:
                    return ns(.001 if case == "Short" else .05)
                if case.startswith("Blank") and peer == 2:
                    return ns(.07)
                return ns(.01)

            expected = sorted((t + duration(peer, kind), peer) for t, peer, kind, *_ in self.frames("tx"))
            require(ends == expected, f"{case} modem end times {ends} vs {expected}")

    def frames(self, direction, kind=None, node=None):
        return [(ns(t), int(peer), *map(int, rest)) for event, t, peer, *rest in self.events
                if event == direction and (kind is None or int(rest[0]) == kind)
                and (node is None or int(peer) == node)]


def clocks(trials):
    for name, separation in [("Free", .144), ("Perfect", 0)]:
        m = trials[name].metrics
        near(m[2, "localSeconds"] - m[1, "localSeconds"], separation, 2e-6, name)
    restart = trials["Restart"]
    require(len(restart.frames("rx", 1, 2)) == 3 and not restart.frames("tx", 2),
            "stopped probe or restarted profile replayed")
    fit = trials["Fit"]
    m = fit.metrics
    near(m[2, "estimatedRate"], 1.000020, 2.5e-7, "beacon slope")
    near(m[2, "estimatedOffset"], .250, 3e-6, "offset")
    near(m[2, "holdoutMapped"], 14.11, 5e-6, "held-out reception")
    require(abs(m[2, "holdoutLocal"] / m[2, "estimatedRate"] - 14.11) > .249, "rate-only control")
    require(fit.starts == [(NS, 1), (3*NS, 1), (5*NS, 1), (ns(5.21), 2),
                           (ns(5.32), 1), (14*NS, 1)], "beacon and probe costs")
    bias = (trials["AsymmetricExact"].metrics[2, "holdoutMapped"]
            - trials["ExactSkew"].metrics[2, "holdoutMapped"])
    near(bias, .010, 1e-9, "request delay bias")
    for case, deliveries in [("Expire", 0), ("Refresh", 1)]:
        trial = trials[case]
        require(trial.metrics[2, "updates"] == 1 + deliveries and trial.metrics[2, "withheld"] == 1
                and trial.metrics[2, "holdoutValid"] == 0, case)
        require(len(trial.frames("tx", 4)) == len(trial.frames("rx", 4, 1)) == deliveries, case)
        if deliveries:
            near(trial.frames("rx", 4, 1)[0][0], ns(20.01), 5000, "resumed slot")


def access(trials):
    for case, guard in [("Far", 0), ("Near", 0), ("Collision", 0), ("Separate", 100000),
                        ("Fixed", 100000), ("Adaptive", 20000)]:
        trial = trials[case]
        tolerance = 5000 if case in ("Fixed", "Adaptive") else 0
        arrivals = [(time + (500000000 if peer == 2 else 100000000), peer)
                    for time, peer, *_ in trial.frames("tx", 4)]
        expected = [(ns(10.5), 2), (ns(10.5) + (10000000 + guard if guard else 0), 3)]
        if case in ("Far", "Near"):
            expected = [expected[int(case == "Near")]]
        require(len(arrivals) == len(expected), case)
        for (time, peer), (target, station) in zip(arrivals, expected):
            near(time, target, tolerance, case)
            require(peer == station, case)
        receipts = [(t - 10000000, src) for t, _, _, src, dst, sample, *_ in trial.frames("rx", 4, 1)
                    if src == sample and dst == 1]
        require(len(receipts) == len(trial.frames("rx", 4, 1)), "unexpected sample identity")
        require(receipts == ([] if case == "Collision" else arrivals), f"{case} {receipts}")

    # Fixed seed 0 draws 5 ms on the first retry.
    for case in ["Clear", "LongWait", "Lost", "Early", "Boundary", "Late"]:
        trial = trials[case]
        leg = ns(.1 if case == "LongWait" else .06)
        expected = [(NS, 1, 11), (NS + leg, 2, 12)]
        if case in ("Early", "Boundary", "Late"):
            offset = {"Early": -1, "Boundary": 0, "Late": 1}[case]
            expected.append((ns(1.04) + offset, 3, 11))
            require(not trial.frames("rx", 11, 1), "hidden transmitter visible")
        if case == "Early":
            expected.append((ns(1.10) - 1, 2, 13))
        if case in ("Early", "Lost"):
            retry = ns(1.865) - 1 if case == "Early" else ns(1.925)
            expected.extend([(retry, 1, 11), (retry + ns(.06), 2, 12), (retry + ns(.18), 1, 14)])
        else:
            expected.append((NS + 2 * leg + ns(.04 if case == "LongWait" else .06), 1, 14))
        require(sorted(expected) == [frame[:3] for frame in trial.frames("tx")], case)
        data_start, _, _ = expected[-1]
        attempt = 2 if case in ("Early", "Lost") else 1
        require(trial.frames("rx", 14, 2) == [(data_start + leg, 2, 14, 1, 2, attempt, 0, 0)],
                f"{case} data identity or arrival")
        require(trial.metrics[2, "dataReceived"] == 1 and trial.metrics[1, "deferrals"] == (case == "Early"), case)
        require(trial.frames("timeout") == ([(ns(1.22), 1, 1)] if case == "Lost" else []), case)
        require(trial.frames("forget") == ([(ns(1.69), 2, 1)] if case == "Lost" else []), case)


def routing(trials):
    for case, deliveries, count in [("Flood", 1, 3), ("Depth", 0, 1)]:
        trial = trials[case]
        require(trial.metrics[4, "sinkUnique"] == deliveries and len(trial.starts) == count, case)
    for case in ("Recovery", "Removed", "Stale", "Shortcut"):
        trial = trials[case]
        depths = [60000, 80000, 30000, 0]
        require(trial.frames("tx", 7) == [(ns(.1 + .2 * i), i + 1, 7, 0, depth, 0, 0)
                                         for i, depth in enumerate(depths)], "discovery " + case)
        links = {(1, 2), (2, 3), (3, 4)}
        if case == "Shortcut":
            links.add((1, 3))
        if case == "Removed":
            links.remove((2, 3))
        links |= {(v, u) for u, v in links}
        require(sorted((src, dst) for _, dst, _, src, *_ in trial.frames("rx", 7)) == sorted(links), case)
        failed = case in ("Removed", "Stale")
        require(trial.metrics[4, "unique"] == int(not failed), case)
        require(trial.metrics.get((1, "searchTimeout"), 0) == int(failed), case)
        route = [(src, dst) for _, src, _, dst, origin, *_ in trial.frames("tx", 10) if origin == 1]
        expected = [(1, 3), (3, 4)] if case == "Shortcut" else [(1, 2), (2, 3), (3, 4)]
        require(route == ([] if failed else expected), case)
        require(len(trial.frames("tx", 8)) == int(case != "Shortcut"), case)
        require(len(trial.frames("tx", 9)) == int(case == "Recovery"), case)
        require(len(trial.starts) == (5 if failed else 6 if case == "Shortcut" else 9), case)
    route_m = [dist(a, b) for a, b in zip([(0, 60), (60, 80), (120, 30)], [(60, 80), (120, 30), (180, 0)])]
    delivery = NS + sum(ns(.01 + r / 1500) for r in [route_m[0], route_m[0], *route_m])
    near(ns(trials["Recovery"].metrics[4, "deliverySeconds"]), delivery, 1, "sink receive time")
    near(trials["Recovery"].metrics[1, "searchSeconds"], 2 * (.01 + dist((0,60), (60,80)) / 1500),
         1e-9, "escape exchange")


PHONES = {2: (300, 0), 3: (0, 450), 4: (-300, 0), 5: (0, -450)}


def solutions(trial, phones):
    # Collector input is the payload of each delivered report. Never use UDP receipt time.
    reports = trial.frames("rx", 6, 1)
    times = {src: mapped / NS for _, _, _, src, dst, _, mapped, flags in reports
             if dst == 1 and flags == 2 * ns(.01) + 1}
    if set(times) != set(phones) or len(reports) != 4:
        return set()
    grid = range(-200, 201, 50)
    candidates = set()
    for x in grid:
        for y in grid:
            epochs = [times[i] - dist((x, y), pos) / 1500 for i, pos in phones.items()]
            if max(epochs) - min(epochs) <= .020010:
                candidates.add((x, y))
    return candidates


def survey(trials):
    boundary = ns(15.21)
    for case, delta in (("BlankBefore", -1000), ("BlankAt", 0), ("BlankAfter", 1000)):
        trial = trials[case]
        require([t for t, *_ in trial.frames("tx", 4, 2)] == [boundary + delta], case)
        require([t for t, *_ in trial.frames("tx", 5, 6)] == [ns(15)], case)
        ticks = [int(row[3]) for row in trial.events if row[0] == "detection" and row[2] == "2"]
        require(ticks == ([] if delta < 0 else [boundary]) and trial.metrics[2, "triggers"] == len(ticks),
                f"{case} wrong detections {ticks}")

    for case in ("Silence", "EqualSteps", "Event", "Traffic", "Overlap", "Unaligned", "Short", "Blank", "OtherBand"):
        if case not in ("Silence", "Traffic"):
            require(len(trials[case].frames("tx", 5, 6)) == 1, "missing event source " + case)
        if case in ("Traffic", "Overlap"):
            require(len(trials[case].frames("tx", 4, 7)) == 1, "missing traffic " + case)
        events = [row for row in trials[case].events if row[0] == "detection"]
        false = missed = ambiguous = 0
        for peer, position in PHONES.items():
            ticks = [int(row[3]) for row in events if int(row[2]) == peer]
            if case == "EqualSteps":
                power, = [float(row[4]) for row in events if int(row[2]) == peer]
                near(power, 2e-6, 1e-12, "equal amplitude")
            if case in ("Event", "Traffic", "Overlap"):
                # Static direct path, Thorp absorption at 11.52 kHz in dB/km.
                distance = dist((0, 0), position)
                gain = distance ** -1.5 * 10 ** (-1.5282278765 * (distance - 1) / 10000)
                emitted = {"Event": 2e-6, "Traffic": 1e-6, "Overlap": 3e-6}[case]
                power, = [float(row[4]) for row in events if int(row[2]) == peer]
                near(power, emitted * gain + 1e-15, 1e-15, f"{case} in-band W at peer {peer}")
            require(len(ticks) == trials[case].metrics[peer, "triggers"], case)
            if case in ("Silence", "OtherBand", "Traffic"):
                false += len(ticks)
                continue
            start = ns(15 + dist((0, 0), position) / 1500) + (ns(.009) if case == "Unaligned" else 0)
            end = start + (ns(.001) if case == "Short" else ns(.05)) + ns(.01)
            matches = [t for t in ticks if start <= t <= end]
            missed += int(not matches)
            false += len(ticks) - int(bool(matches))
            if matches:
                near(matches[0] - start, ns(.011 if case == "Unaligned" else .01), 0, case)
                if case == "Overlap":
                    ambiguous += any(row[0] == "detection" and int(row[2]) == peer and int(row[3]) == matches[0]
                                     for row in trials["Traffic"].events)
        expected = {"Traffic": (4, 0, 0), "Overlap": (0, 0, 4), "Short": (0, 4, 0),
                    "Blank": (3, 1, 0)}.get(case, (0, 0, 0))
        if case == "Event":
            reports = trials[case].frames("tx", 6)
            require(len(reports) == 4 and all(row[-2:] == (0, 2 * ns(.01)) for row in reports),
                    "uncorrected detections have no valid reference timestamp")
        if case == "Blank":
            require(trials[case].metrics[2, "triggers"] == 0, "own radio blanking")
        require((false, missed, ambiguous) == expected, case)
        print(f"{case}: false={false}, missed={missed}, also in traffic control={ambiguous}")

    for case in ("Locate", "Missing", "ExpiredSurvey", "Ambiguous"):
        trial = trials[case]
        phones = PHONES if case != "Ambiguous" else {**PHONES, 3: (450, 0), 5: (-450, 0)}
        candidates = solutions(trial, phones)
        reports = trial.frames("rx", 6, 1)
        require(len(reports) == (3 if case == "Missing" else 4), case)
        if case == "Locate":
            require(candidates == {(0, 0)}, "location")
            stamps = {row[3]: row[6] for row in reports}
            near(stamps[3] - stamps[2], ns(.1), 10000, "differential arrival")
            for peer, position in phones.items():
                near(stamps[peer], ns(15.01 + dist((0, 0), position) / 1500), 5000, "mapped window end")
        elif case == "Ambiguous":
            require({(0, -150), (0, 150)} <= candidates, "reflection ambiguity")
        else:
            require(not candidates, case)
            if case == "ExpiredSurvey":
                require(sum(row[-1] % 2 == 0 for row in reports) == 1, "expiry flag")
        print(f"{case}: {len(candidates)} candidates, " + ("resolved" if len(candidates) == 1 else "unresolved"))


def mobile(trials):
    client = trials["Receding"]
    beacons = client.frames("rx", 1, 2)
    require([row[0] for row in beacons] == [ns(t + .11 + .001 * t) for t in (1, 3, 5, 14)],
            "mobile beacon geometry")
    m = client.metrics
    near(m[2, "estimatedRate"], 1.000020 * 1.001, 2.5e-7, "motion interpreted as skew")
    error = m[2, "holdoutMapped"] - beacons[-1][0] / NS
    near(error, -.002846, .000005, "moving holdout bias")
    superseded = trials["Superseded"]
    require(superseded.metrics[2, "updates"] == 2 and superseded.metrics[2, "withheld"] == 1
            and not superseded.frames("tx", 4), "refresh must cancel superseded release")
    for case in ("MovingPair", "MovingGuard"):
        trial = trials[case]
        far, close = trial.frames("tx", 4)
        require(far[1] == 2 and close[1] == 3 and len(trial.starts) == 10, case)
        arrivals = [far[0] + ns(.5 + .001 * far[0] / NS), close[0] + ns(.1)]
        receipts = [(t - ns(.01), src, sample) for t, _, _, src, _, sample, *_ in trial.frames("rx", 4, 1)]
        if case == "MovingPair":
            require(abs(arrivals[1] - arrivals[0]) < ns(.01) and not receipts, case)
        else:
            require(arrivals[1] > arrivals[0] + ns(.01)
                    and receipts == [(arrivals[0], 2, 2), (arrivals[1], 3, 3)], case)
        print(f"{case}: signed arrival gap {(arrivals[1] - arrivals[0]) / 1e6:.3f} ms, "
              f"{len(receipts)} deliveries, {len(trial.starts) * 10} ms aggregate airtime")
    for case in ("Departing", "Rediscover"):
        trial = trials[case]
        links = [(1, 2), (2, 1), (3, 4), (4, 3)]
        if case == "Departing":
            links.extend([(2, 3), (3, 2)])
        require(sorted((src, dst) for _, dst, _, src, *_ in trial.frames("rx", 7)) == sorted(links), case)
        route = [(src, dst) for _, src, _, dst, *_ in trial.frames("tx", 10)]
        require(route == ([(1, 2), (2, 3)] if case == "Departing" else []), case)
        require(len(trial.starts) == (8 if case == "Departing" else 5) and trial.metrics[4, "unique"] == 0
                and trial.metrics.get((1, "searchTimeout"), 0) == int(case == "Rediscover"), case)
    print(f"Receding: mapped holdout error {error * 1000:.3f} ms")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    add_jobs(parser)
    storage = parser.add_mutually_exclusive_group()
    storage.add_argument("--output", type=Path, help="create a fresh result directory")
    storage.add_argument("--read", type=Path, help="recheck existing output without launching simulations")
    args = parser.parse_args()
    if args.output:
        args.output.mkdir(parents=True)
    directory = (args.read or args.output or Path(tempfile.mkdtemp(prefix="oceanaccess-"))).resolve()
    print(directory, flush=True)
    if not args.read:
        with ThreadPoolExecutor(args.jobs) as executor:
            list(executor.map(lambda c: run(directory, args.mode, c), CASES))
            list(executor.map(lambda c: invalid(directory, args.mode, c), INVALID))
    for case, (_, diagnostic) in INVALID.items():
        require(diagnostic in (directory / ("invalid-" + case + ".log")).read_text(), case)
    trials = {case: Trial(directory, case) for case in CASES}
    clocks(trials)
    access(trials)
    routing(trials)
    survey(trials)
    mobile(trials)
    print(f"PASS {len(trials)} acoustic trials")


if __name__ == "__main__":
    main()
