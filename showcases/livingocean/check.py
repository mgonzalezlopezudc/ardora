# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the Living Ocean controls and check observable station, radio, buoy and shore evidence."""

import argparse
import csv
import json
import math
import re
from pathlib import Path
import struct
import subprocess
import tempfile

import field
import quality

HERE = Path(__file__).resolve().parent
RECORD = struct.Struct(">BIQQHBBQd")
CORE = "Full Replay Slow SlowReplay Constant Suppress Lost Missed Sleep Outage Collide Adaptive Pulse".split()
MANAGED = "Control LostReply EqualBoundary Poll Notify Refuse EarlyAlert".split()
SPECIAL = "Hysteresis Batch Alert NoAlert Oxygen OxygenGap OxygenPulse WrongUnit Monterey".split()
INVALID = {"Invalid": "Invalid live sensor configuration", "Mixed": "A live sensor cannot also replay a trace"}
GATEWAY = "buoy.app[0]"
SINK = "shore.app[0]"
STATIONS = range(1, 4)
NS = 10**9


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def simulate(root, mode):
    meta = field.monterey(root)
    require(meta["acquisitions"] == 37 and (root / "field.csv").read_bytes() == (HERE / "field.csv").read_bytes(),
            "Field extract mismatch")
    for case in [*CORE, *SPECIAL, *MANAGED, *INVALID]:
        out = root / case
        out.mkdir()
        if case == "SlowReplay":
            for k in STATIONS:
                with (out / f"slow{k}.csv").open("w") as stream:
                    print("timeNs,valueC", file=stream)
                    for t in range(41):
                        print(f"{t * NS},{truth(case, t, (k-1)*10)}", file=stream)
        run(case, out, mode)
    for k in STATIONS:
        for config in ("NumericThreshold", "NumericEverySample"):
            out = root / f"{config}{k}"
            out.mkdir()
            run(config, out, mode, k)


def run(case, out, mode, legacy=0):
    print(case, legacy, flush=True)
    command = ["/usr/bin/time", "-o", str(out / "resources"), "-f", "%e %M",
               "ardora", "--" + mode, "-u", "Cmdenv", "-c", case, "-r", "0", f"--result-dir={out}"]
    cwd = HERE
    if legacy:
        cwd = HERE.parents[1] / "examples/maritimegateway"
        command += ["-f", "numeric-workload.ini", "--sim-time-limit=45s", "--*.sensor.app[0].recordCount=41",
                    f'--*.sensor.app[0].sampleTrace="{HERE / f"{legacy*10}.csv"}"',
                    f'--*.recorder.outputFile="{out / "observations.csv"}"']
    with (out / "run.log").open("w") as log:
        proc = subprocess.run(command, cwd=cwd, stdout=log, stderr=subprocess.STDOUT)
    require(bool(proc.returncode) == (case in INVALID), (out / "run.log").read_text()[-1200:])


def truth(case, t, x):
    elapsed = t - 10 - x
    if case == "Constant" or elapsed < 0 or (case == "Pulse" and elapsed >= 1):
        return 12
    if case.startswith("Slow"):
        return 16 - 4 * math.exp(-elapsed / 2)
    return 16


def load(out, horizon=None):
    stop = horizon or (21605 if out.name == "Monterey" else 45)
    require(f"Simulation time limit reached -- at t={stop}s" in (out / "run.log").read_text(), out)
    scalars, vectors, ids = {}, {}, {}
    for line in next(out.glob("*.sca")).read_text().splitlines():
        if line.startswith("scalar "):
            _, module, key, value = line.split(maxsplit=3)
            if " " not in value:
                scalars[module.split(".", 1)[1], key] = float(value)
    with next(out.glob("*.vec")).open() as stream:
        for line in stream:
            if line.startswith("vector "):
                _, index, module, key, *_ = line.split()
                ids[index] = module.split(".", 1)[1], key.split(":")[0]
                vectors[ids[index]] = []
            elif line[0].isdigit():
                index, _, time, value = line.split()
                vectors[ids[index]].append((float(time), float(value)))
    events = {kind: {} for kind in ("sent", "ingress0", "egress0", "received")}
    with (out / "observations.csv").open() as stream:
        for row in csv.DictReader(stream):
            if row["kind"] in events:
                stage = events[row["kind"]]
                wire = bytes.fromhex(row["recordHex"])
                require(wire not in stage, (out, row))
                stage[wire] = float(row["timeSeconds"])
    return scalars, vectors, events


def close(actual, expected):
    require(abs(actual - expected) < 1.1e-9, (actual, expected))


def energy(vec, stop):
    total = 0
    for device in ["buoy", "sensor[0]", "sensor[1]", "sensor[2]"]:
        power = vec[device + ".energyStorage", "powerConsumption"]
        require(power and power[0][0] == 0, device)
        total += sum(watts * (end - start) for (start, watts), (end, _) in zip(power, power[1:] + [(stop, 0)]))
    return total


def scheduled(case, k):
    if case not in ("Adaptive", "Pulse"):
        return list(range(41))
    # First 4 s tick at or beyond the front. A one-second pulse at an
    # exact tick causes a second rapid change one second later.
    change = math.ceil(10*k/4)*4
    if case == "Pulse" and change != 10*k:
        return list(range(0, 41, 4))
    return [*range(0, change+1, 4), *([change+1] if case == "Pulse" else []),
            *range(change + (2 if case == "Pulse" else 1), 41, 4)]


def check_records(case, scalars, vectors, events):
    expected = {}
    samples = {}
    for k in STATIONS:
        station = f"sensor[{k-1}]"
        app = station + ".app[0]"
        times = scheduled(case, k)
        samples[k] = [(t, truth(case, t, 10*(k-1))) for t in times]
        require(scalars[app, "sampled"] == len(times) and scalars[app, "suppressedByCap"] == 0, app)
        if not case.endswith("Replay"):
            close(scalars[app, "acquisitionEnergyJ"], len(times)*0.005)
            for actual, expected_sample in zip(vectors[app, "measurement"], samples[k], strict=True):
                require(actual[0] == expected_sample[0], actual)
                close(actual[1], expected_sample[1])
        states = vectors[station + ".wlan[0].radio", "transmissionState"]
        frames = [(t, states[i+1][0]) for i, (t, state) in enumerate(states) if state == 2]
        reports = [0, k*10] if case in ("Suppress", "Missed") else times
        wires = [wire for wire in events["sent"] if RECORD.unpack(wire)[1] == k]
        for seq, (t, (start, end), wire) in enumerate(zip(reports, frames, wires, strict=True)):
            close(start, t + 0.01 + (0 if case == "Collide" else 0.25*(k-1)))
            close(end, start + 0.1832)
            value = RECORD.unpack(wire)[-1]
            close(value, truth(case, t, 10*(k-1)))
            require(wire == RECORD.pack(1, k, seq, t*NS, 18, 1, 1, times.index(t), value)
                    and events["sent"][wire] == t, (case, wire))
            expected[wire] = end + math.hypot(150, (k-1)*10)/1500
    require(expected.keys() == events["sent"].keys(), case)
    if case == "Collide":
        expected.clear()
    if case in ("Lost", "Sleep", "Missed"):
        del expected[RECORD.pack(1, 1, 1 if case == "Missed" else 10, 10*NS, 18, 1, 1, 10, 16)]
    for kind in ("ingress0", "egress0", "received"):
        require(events[kind].keys() == expected.keys(), (case, kind))
    last = -1
    for wire, arrival in sorted(expected.items(), key=lambda item: item[1]):
        close(events["ingress0"][wire], arrival)
        last = max(arrival, last + 0.1, 11 if case == "Outage" and 10 <= arrival < 11 else 0)
        close(events["egress0"][wire], last)
        close(events["received"][wire], last + 0.00000765)
    return samples


def score(case, vectors, events, samples, report):
    delays = []
    errors = {}
    for k in STATIONS:
        incoming = [(t, data[3] / NS, data[-1]) for wire, t in events["ingress0"].items()
                    if (data := RECORD.unpack(wire))[1] == k]
        if case != "Constant":
            delays.append(dict(sensor=next((t-10*k for t, v in samples[k] if v >= 14), None),
                               buoy=next((t-10*k for t, _, v in incoming if v >= 14), None),
                               shore=next((t-10*k for wire, t in events["received"].items()
                                           if (data := RECORD.unpack(wire))[1] == k and data[-1] >= 14), None)))
        observed = dict(vectors[f"estimate[{k-1}]", "estimate"])
        for t in range(41):
            at = t + 0.9
            newest = max(((a, v) for r, a, v in incoming if r <= at), default=None)
            if newest is None or at-newest[0] >= 5:
                require(at not in observed, (case, k, at))
                continue
            close(observed[at], newest[1])
            for x in range(0, 21, 5):
                if min(STATIONS, key=lambda source: abs(10*(source-1)-x)) == k:
                    field_case = case if case in ("Constant", "Pulse") else "Full"
                    errors[at, x] = (observed[at] - truth(field_case, at, x))**2
    report.update(delaysSeconds=delays, missedAtBuoy=sum(row["buoy"] is None for row in delays),
                  uncoveredFraction=1-len(errors)/205, rmseC=rmse(errors.values()))
    return errors


def rmse(values):
    return math.sqrt(sum(values)/len(values)) if values else None


def management(case, scalars, vectors, report):
    station, manager = "sensor[0].app[0]", "buoy.app[1]"
    expected = {
        "Control": ([1, 2, 2, 1, 3, 4], [4, 5, 5, 6, 6, 4]),
        "LostReply": ([1, 2, 1, 3, 4], [4, 5, 6, 6, 4]),
        "Refuse": ([1, 2, 2, 3], [6, 5, 6, 4]),
        "EqualBoundary": ([1], [5]),
        "Notify": ([1, 1], [5, 7]),
        "Poll": ([1, 2, 3, 4], [5, 4, 4, 4]),
        "EarlyAlert": ([], []),
    }
    ids, ops = expected[case]
    times = [0, 5, 10, 12, 14, 16, 18, 20]
    if case == "EqualBoundary":
        times = [0, 5, 10, 15, 17, 19]
    if case == "EarlyAlert":
        times = [0, 3, 5, 10, 15, 20]
        require(scalars[station, "alertSamplesScheduled"] == 1, case)
    require(vectors[station, "measurement"] == [(t, 12) for t in times], case)
    require(scalars[station, "intervalChanges"] == (case != "EarlyAlert"), case)
    require(scalars[station, "repeatedCommands"] == (case in ("Control", "LostReply")), case)
    intervals = [0 if op == 6 else 5000 if op == 4 and i == 1 else 2000 for i, op in zip(ids, ops)]
    for name, values in (("transaction", ids), ("replyOperation", ops), ("intervalMs", intervals)):
        require([v for t, v in vectors[manager, name]] == values, (case, name))
    cost = scalars[manager, "managementTxBytes"] + scalars[station, "controlBytesSent"]
    report.update(commandAndReplyBytes=cost, managedSamplesSeconds=times)
    if case in ("Poll", "Notify"):
        require(cost == (36 if case == "Notify" else 96), cost)
        stale = vectors[manager, "replyOperation"][1][0] - 10
        close(stale, 0.25)
        report.update(staleSeconds=stale)


def special(out, scalars, vectors, events, report):
    case = out.name
    if case == "Hysteresis":
        app = "sensor[0].app[0]"
        require(vectors[app, "intervalReason"][:7] == [(0, 2), (4, 2), (8, 2), (12, 1),
                                                       (13, 3), (14, 3), (15, 2)], case)
        require([t for t, _ in vectors[app, "measurement"]][:8] == [0, 4, 8, 12, 13, 14, 15, 19], case)
    elif case == "Batch":
        expected = set()
        for k in STATIONS:
            for t in range(0, 41, 2):
                count = 2 if t < 40 else 1
                body = struct.pack(">BH", 1, count)
                for i in range(t, t+count):
                    body += struct.pack(">QQHBBQd", i, i*NS, 18, 1, 1, i, 12 if i < 10*k else 16)
                flush = t + (1 if count == 2 else 2)
                expected.add(struct.pack(">BIQQH", 1, k, t//2, flush*NS, len(body)) + body)
        require(scalars[SINK, "uniqueBatchItems"] == 123 and all(stage.keys() == expected for stage in events.values()), case)
    elif case in ("Alert", "NoAlert"):
        active = case == "Alert"
        times = list(range(0, 41, 5))
        if active:
            times.insert(3, 12.176666667)
        require(vectors["sensor[1].app[0]", "measurement"] == [(t, 12) for t in times], case)
        require(len(events["received"]) == 52 + active and scalars["sensor[0].app[0]", "controlBytesSent"] == 12*active, case)
    elif case == "Monterey":
        with (out.parent / "field.csv").open() as stream:
            expected = [RECORD.pack(1, 1, i, i*600*NS, 18, 1, 1, i, float(row["valueC"]))
                        for i, row in enumerate(csv.DictReader(stream))]
        require(len(expected) == 37 and all(list(stage) == expected for stage in events.values()), case)
        close(events["received"][expected[-1]], 21600.29320765)
        pending = [int(n) for n in re.findall(r"in FES: (\d+)", (out / "run.log").read_text())]
        require(pending and pending[-1] <= pending[0], pending)
        report.update(finalPendingEvents=pending[-1])
    else:
        expected = set()
        for k in STATIONS:
            for t in range(41):
                front = t == k*10 if case == "OxygenPulse" else t >= k*10
                expected.add(RECORD.pack(1, k, t, t*NS, 18, 1, 2, t, (2 if case == "OxygenPulse" else 4) if front else 8))
        require(events["sent"].keys() == expected, case)
        if case == "OxygenGap":
            expected.remove(RECORD.pack(1, 1, 10, 10*NS, 18, 1, 2, 10, 4))
        require(events["ingress0"].keys() == expected == events["egress0"].keys(), case)
        if case == "WrongUnit":
            require(scalars[SINK, "malformed"] == 123 and not events["received"], case)
            return
        require(events["received"].keys() == expected, case)
        flags = quality.process(out / "observations.csv", out / "quality.csv")
        require(len(flags) == 123 and sum(r["spike"] == 4 for r in flags) == (3 if case == "OxygenPulse" else 0), case)
        require(sum(r["gap"] == 4 for r in flags) == (case == "OxygenGap"), case)
        require(all(r["flat"] == 4 for r in flags if r["sampleSequence"] == 4), case)


def evaluate(root):
    results, errors = {}, {}
    for case, message in INVALID.items():
        require(message in (root / case / "run.log").read_text(), case)
    for k in STATIONS:
        for config in ("NumericThreshold", "NumericEverySample"):
            s, _, e = load(root / f"{config}{k}")
            times = [0, k*10] if config == "NumericThreshold" else range(41)
            expected = [RECORD.pack(1, 42, seq, t*NS, 18, 1, 1, t, 12 if t < k*10 else 16) for seq, t in enumerate(times)]
            require(list(e["sent"]) == expected == list(e["received"]), (config, k))
            require(s["sensor.app[0]", "sampled"] == 41 and s["sensor.app[0]", "suppressedByCap"] == 0, config)
    for case in [*CORE, *SPECIAL, *MANAGED]:
        out = root / case
        s, v, e = load(out)
        seconds, peak = (out / "resources").read_text().split()
        for key in ("overflow", "queued", "expiredInQueue", "discardedOnStop"):
            require(s[GATEWAY, key] == 0, (case, key))
        require(s[GATEWAY, "accepted"] == len(e["ingress0"]) == len(e["egress0"]), case)
        require(s[SINK, "unique"] == len(e["received"]), case)
        require(all(val == 0 for (_, key), val in s.items() if key == "droppedPacketsQueueOverflow:count"), case)
        stop = 21605 if case == "Monterey" else 45
        count = int(sum(value for (_, key), value in s.items() if key == "sampled"))
        delivered = int(s.get((SINK, "uniqueBatchItems"), len(e["received"])))
        acquisition = count*0.005
        radio = energy(v, stop)
        airtime = sum(states[i+1][0] - t for (_, signal), states in v.items() if signal == "transmissionState"
                      for i, (t, state) in enumerate(states) if state == 2)
        require(airtime > 0, case)
        report = dict(radiatedJ=airtime*1e-6, wallSeconds=float(seconds), peakKiB=int(peak), horizonSeconds=stop, sampled=count,
                      submitted=len(e["sent"]), admitted=len(e["ingress0"]), deliveredSamples=delivered,
                      acquisitionJ=acquisition, radiosJ=radio, joulesPerSample=(acquisition+radio)/delivered if delivered else None)
        if case in CORE:
            samples = check_records(case, s, v, e)
            errors[case] = score(case, v, e, samples, report)
        elif case in MANAGED:
            management(case, s, v, report)
        else:
            special(out, s, v, e, report)
        results[case] = report
    require(results["Sleep"]["radiosJ"] < results["Full"]["radiosJ"], "No energy saving")
    require(results["Missed"]["delaysSeconds"][0] == dict(sensor=0, buoy=None, shore=None), "Missing notification")
    close(results["Lost"]["delaysSeconds"][0]["buoy"], 1.2932)
    require(results["Pulse"]["missedAtBuoy"] == 2 and results["Slow"]["delaysSeconds"][0]["sensor"] == 2, "Detection")
    policies = ("Full", "Suppress", "Adaptive")
    overlap = set.intersection(*(set(errors[c]) for c in policies))
    for case in policies:
        results[case].update(commonPoints=len(overlap), commonRmseC=rmse([errors[case][p] for p in overlap]))
    (root / "results.json").write_text(json.dumps(results, indent=2, allow_nan=False) + "\n")
    columns = ("horizonSeconds sampled submitted admitted deliveredSamples acquisitionJ radiosJ radiatedJ "
               "joulesPerSample missedAtBuoy uncoveredFraction rmseC commonPoints commonRmseC "
               "commandAndReplyBytes staleSeconds").split()
    with (root / "results.csv").open("w") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["case", *columns])
        for case, row in results.items():
            writer.writerow([case, *[format(row[k], ".12g") if row.get(k) is not None else "" for k in columns]])
    print(f"Verified {len(results)} simulations, {len(INVALID)} rejected configurations and six legacy controls in", root)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--output", type=Path)
    output.add_argument("--read", type=Path)
    args = parser.parse_args()
    if args.read:
        evaluate(args.read)
    else:
        directory = args.output.resolve() if args.output else Path(tempfile.mkdtemp(prefix="living-ocean-"))
        if args.output:
            directory.mkdir(parents=True)
        print(directory, flush=True)
        simulate(directory, args.mode)
        evaluate(directory)
