# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the native survey and replay verified shore observations through Observatory XI."""
import argparse
import csv
import json
from math import isclose, isfinite
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "tests/maritime")]
from evidence import digest, result_metadata
from research import environment
from showcases.observatoryxi.model import detect

SECOND = 10**12
STOP = 123
SITES = {42: 9, 43: 10, 44: 17}
SENSORS = ("source", "neighbour[0]", "neighbour[1]")
MODEMS = (*SENSORS, "relay", "gateway")
CASES = {
    "Coast": ("ter",) * 3, "Orbit": ("sat", "dtn", "dtn"), "Vessel": ("dtn",) * 3,
    "Expiry": ("dtn",) * 3, "Overlap": ("ter",), "Collinear": (),
    "Quiet": ("ter",) * 3, "Hover": ("ter",) * 3,
}


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def capture(path):
    with path.open() as stream:
        rows = list(csv.DictReader(stream))
    times = [int(row["time_ticks"]) for row in rows]
    check(times == sorted(times) and times[0] == 0 and times[-1] == STOP * SECOND
          and rows[-1]["event"] == "finished" and all(r["scale_exp"] == "-12" for r in rows),
          f"{path}: incomplete or unordered capture")
    received = [r for r in rows if r["event"] == "receipt"]
    check([r["result"] for r in rows if r["event"] == "sinkTotal"] == [str(len(received))]
          and sorted((int(r["source_id"]), r["result"]) for r in rows if r["event"] == "sourceTotal")
          == [(i, "1") for i in SITES], f"{path}: wrong endpoint totals")
    return [r for r in rows if r["event"] not in ("sinkTotal", "receipt")], received


def packets(directory, name):
    events, radio = capture(directory / f"{name}.csv")
    other, bundles = capture(directory / f"{name}-dtn.csv")
    check(events == other, "Inconsistent gateway histories")
    routes = dict(zip(SITES, CASES[name]))
    delivered = {} if name == "Expiry" else routes
    for records, dtn in ((radio, False), (bundles, True)):
        check(sorted(int(r["source_id"]) for r in records) ==
              [i for i, route in delivered.items() if (route == "dtn") == dtn], "Unexpected shore receipts")
    history = {i: {} for i in SITES}
    for r in events + radio + bundles:
        kind = r["event"]
        if kind in ("sourceTotal", "finished", "queue"):
            continue
        i = int(r["source_id"])
        check(i in SITES and r["sequence"] == "0" and kind not in history[i], "Invalid packet identity")
        history[i][kind] = r
    rows = []
    for i, stages in history.items():
        route = routes.get(i)
        expected = {"sent"}
        if route:
            expected.update(("admission", "handoff", "completion"))
        if i in delivered:
            expected.add("receipt")
        check(set(stages) == expected, f"{name}/{i}: unexpected packet history")
        times = {key: int(row["time_ticks"]) for key, row in stages.items()}
        sent = times["sent"]
        check(sent == (66010000000000 if i == 44 and name == "Overlap" else (63 + 3 * (i - 42)) * SECOND)
              and stages["sent"]["bearer"] == "acoustic", "Wrong offered traffic")
        payload = ("LOW_" if name == "Quiet" and i == 44 else "HIGH") + f"{i:06}"
        wire = struct.pack(">BIQQH", 1, i, 0, sent // 1000, 10) + payload.encode()
        check(all(bytes.fromhex(r["wire_hex"]) == wire for key, r in stages.items() if key != "completion"),
              f"{name}/{i}: observation bytes changed")
        if route:
            handoff, completion = stages["handoff"], stages["completion"]
            check(sent < times["admission"] <= times["handoff"] <= times["completion"]
                  and handoff["bearer"] == completion["bearer"] == route
                  and handoff["request_id"] == completion["request_id"] and completion["result"] == "0"
                  and int(handoff["ready_mask"]) == {"ter": 14, "sat": 12, "dtn": 8}[route],
                  "Invalid gateway service sequence")
        if "receipt" in times:
            check(times["handoff"] < times["receipt"] < sent + 50 * SECOND, "Late or impossible receipt")
        rows.append(dict(case=name, source=i, site=SITES[i], high=payload.startswith("HIGH"), bearer=route,
                         **{key + "_ps": times.get(key) for key in ("sent", "admission", "handoff", "receipt", "completion")}))
    return rows


def decisions(rows):
    # All samples belong to frame zero. Preserve subminute arrival times.
    arrivals = sorted((r["receipt_ps"], r["site"], r["bearer"]) for r in rows
                      if r["high"] and r["receipt_ps"] is not None)
    warnings = detect([(t / (60 * SECOND), site, 0, route) for t, site, route in arrivals])
    return warnings[0][0] * 60 if warnings else None


def integral(points):
    check(points and points[0][0] == 0, "Missing initial state")
    total = 0
    for (start, value), (end, _) in zip(points, points[1:] + [(STOP, 0)]):
        check(0 <= start <= end <= STOP and isfinite(value) and value >= 0, "Invalid state trace")
        total += (end - start) * value
    return total


def transmissions(points):
    # INET's transmitting state is 2. A modem may start in receive mode.
    intervals = []
    start = None
    for t, state in points:
        check(state in (0, 1, 2) and 0 <= t <= STOP, "Invalid transmitter state")
        if state == 2:
            check(start is None, "Duplicate transmission start")
            start = t
        elif start is not None:
            check(t > start, "Nonpositive transmission time")
            intervals.append((start, t))
            start = None
    check(start is None, "Incomplete transmitter trace")
    return intervals


def air_and_power(directory, name):
    scalars = {}
    scalar_file = (directory / f"{name}.sca").read_text().splitlines()
    for line in scalar_file:
        if line.startswith(("scalar WarningNetwork.", "par WarningNetwork.")):
            kind, module, key, value = line.split(maxsplit=3)
            scalars[module.removeprefix("WarningNetwork."), key] = value
    vectors, traces = {}, {}
    with (directory / f"{name}.vec").open() as stream:
        check(next(stream).strip() == "version 3" and next(stream).strip() == scalar_file[1]
              and scalar_file[1].startswith(f"run {name}-0-"), "Wrong scalar or vector run")
        for line in stream:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "vector" and fields[3] in ("powerConsumption:vector", "transmissionState:vector"):
                module = fields[2].removeprefix("WarningNetwork.")
                vectors[fields[1]] = module
                traces[module] = []
            elif fields[0] in vectors:
                traces[vectors[fields[0]]].append(tuple(map(float, fields[2:4])))
    energy = {}
    acoustic = []
    for node in MODEMS:
        storage = node + ".energyStorage"
        energy[node] = integral(traces[storage])
        check(isclose(energy[node], STOP * float(scalars[storage, "powerConsumption:timeavg"]), abs_tol=1e-8),
              f"{node}: inconsistent power integration")
        radio = node + ".wlan[1].radio"
        spans = transmissions(traces[radio])
        check(len(spans) == int(scalars[node + ".wlan[1].mac", "sentDownPk:count"])
              and all(isclose(end - start, .1768) for start, end in spans)
              and scalars[radio + ".transmitter.analogModel", "bandwidth"] == "4160Hz"
              and scalars[radio + ".transmitter.analogModel", "centerFrequency"] == "11520Hz",
              f"{node}: inconsistent acoustic transmissions")
        acoustic.extend(spans)
    duration = sum(end - start for start, end in acoustic)
    occupied = last = 0
    for start, end in sorted(acoustic):
        occupied += max(0, end - max(last, start))
        last = max(end, last)
    relay_tx = int(scalars["relay.wlan[1].mac", "sentDownPk:count"])
    relay_errors, buoy_errors = [int(scalars[node + ".wlan[1].mac", "packetDropIncorrectlyReceived:count"])
                                 for node in ("relay", "gateway")]
    check((relay_tx, relay_errors, buoy_errors) == {"Overlap": (1, 1, 1), "Collinear": (3, 0, 3)}.get(name, (3, 0, 0))
          and (duration - occupied > 1e-6) == (name == "Overlap"), "Wrong acoustic outcome")
    check(scalars["relay.mobility", "speed"] == ("0mps" if name == "Hover" else "1mps"), "Wrong relay speed")
    dtn = CASES[name].count("dtn")
    forwarded = 0 if name == "Expiry" else dtn
    for module, key, expected in (("gateway.app[1]", "submitted", dtn), ("collector.agent", "accepted", dtn),
                                  ("collector.agent", "expired", dtn), ("collector.app[0]", "submitted", forwarded),
                                  ("shore.agent", "delivered", forwarded)):
        check(int(scalars[module, key]) == expected, f"{name}: wrong {module} {key}")
    vde = {}
    for bearer in ("ter", "sat"):
        spans = transmissions(traces[f"vessel.{bearer}Radio.transmitter"])
        check(bool(spans) == (bearer in CASES[name]), "Wrong VDE transmitter activity")
        vde[bearer + "_tx_s"] = sum(end - start for start, end in spans)
    return dict(relay_tx=relay_tx, relay_errors=relay_errors, buoy_errors=buoy_errors,
                acoustic_J=sum(energy.values()), auv_modem_J=energy["relay"], acoustic_tx_s=duration,
                acoustic_overlap_s=duration - occupied, acoustic_Hz_s=4160 * occupied, **vde)


def summarize(name, rows, metrics):
    delivered = [r for r in rows if r["receipt_ps"] is not None]
    ages = [(r["receipt_ps"] - r["sent_ps"]) / SECOND for r in delivered]
    warning = decisions(rows)
    check((warning is not None) == (name in ("Coast", "Orbit", "Vessel", "Hover")), "Wrong warning decision")
    delay = warning - 63 if warning is not None else None
    result = dict(case=name, offered=len(rows), received=len(ages), delivery_fraction=len(ages) / len(rows),
                  mean_age_s=sum(ages) / len(ages) if ages else None, warning_delay_s=delay, **metrics)
    return {k: round(v, 9) if isinstance(v, float) else v for k, v in result.items()}


def run(out, mode):
    out.mkdir(parents=True, exist_ok=False)
    env = environment(mode)
    folders = [HERE, HERE.parent / "contactstudy", *(HERE.parent / "maritimegatewayvde" / p for p in ("adaptive", "unified"))]
    sources = [p for d in folders for p in d.iterdir() if p.suffix in (".ini", ".xml", ".ned")]
    sources += [Path(__file__), HERE.parent / "observatoryxi/model.py", HERE.parent / "observatoryviii/decisions.py"]
    def inputs():
        return {str(p.relative_to(ROOT)): digest(p) for p in sorted(sources)}
    env["inputs"] = inputs()
    (out / "environment.json").write_text(json.dumps(env, indent=2))
    runs, summary, records = [], [], []
    for name in CASES:
        work = out / name
        work.mkdir()
        command = ["ardora", "--" + mode, "-u", "Cmdenv", "-c", name, "-r", "0", f"--result-dir={work}"]
        with (work / "simulation.log").open("w") as log:
            subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=120)
        metadata = result_metadata(work)
        check((metadata["config"], metadata["seed"], metadata["run"], metadata["horizon_s"]) ==
              (name, 0, 0, str(STOP)), f"{name}: wrong run identity")
        rows = packets(work, name)
        summary.append(summarize(name, rows, air_and_power(work, name)))
        records.extend(rows)
        runs.append(dict(config=name, command=command, metadata=metadata))
        (out / "runs.json").write_text(json.dumps(runs, indent=2))
    check(inputs() == env["inputs"] and all(digest(Path(env[key])) == env[key + "_sha256"]
                                           for key in ("binary", "inet_binary")), "Changed campaign inputs")
    for filename, rows in (("summary.csv", summary), ("packets.csv", records)):
        with (out / filename).open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    args = parser.parse_args()
    run(args.out.resolve(), args.mode)
