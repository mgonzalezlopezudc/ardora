#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the two A Coruña telemetry runs and embed their checked events offline."""

import argparse
import base64
import csv
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "examples/mobility/maritime/scripts"))
from prepare_bathymetry import BathymetryGrid

DATA = HERE / "data"
CHART = HERE / "../../vdes/coruna/images/coruna-enc.png"
REPLAY = HERE / "replay.html"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read_results(directory, config, log, network, duration):
    sca, = directory.glob("*.sca")
    vec, = directory.glob("*.vec")
    attributes, params, counts, vectors, names = {}, {}, {}, {}, {}
    run_id = None
    for line in sca.read_text().splitlines():
        if line.startswith("run "):
            run_id = line.split()[1]
        elif line.startswith("attr "):
            _, key, value = line.split(maxsplit=2)
            attributes[key] = value
        elif line.startswith((f"par {network}.", f"scalar {network}.")):
            kind, module, key, value = line.split(maxsplit=3)
            name = module.removeprefix(network + ".") + "." + key
            if kind == "scalar":
                if key.startswith('"'):
                    continue
                counts[name] = float(value)
            else:
                params[name] = json.loads(json.loads(value)) if value.startswith('"\\"') else value
    require(run_id and attributes["configname"] == config and attributes["runnumber"] == "0" and
            attributes["seedset"] == "1" and f"Assigned runID={run_id}" in log and
            f"Simulation time limit reached -- at t={duration}s" in log, "Wrong or unfinished simulation")
    lines = vec.read_text().splitlines()
    require([line for line in lines if line.startswith("run ")] == ["run " + run_id],
            "Vectors belong to a different run")
    for line in lines:
        if line.startswith("vector "):
            _, number, module, name, columns = line.split()
            require(columns == "ETV", "Expected event, time and value columns")
            names[number] = (module.removeprefix(network) + "." + name.split(":")[0]).lstrip(".")
            vectors[names[number]] = []
        elif line[:1].isdigit():
            number, _, time, value = line.split()
            vectors[names[number]].append((float(time), float(value)))
    return params, counts, vectors


def bursts(states, active):
    """Match entry and exit, ignoring unrelated idle and mode changes."""
    intervals = []
    start = None
    for time, state in states:
        if state == active:
            require(start is None, "Radio reentered the active state")
            start = time
        elif start is not None:
            intervals.append((start, time))
            start = None
    require(start is None, "Incomplete radio burst")
    return intervals


def trace(rows, config, params, counts, vectors):
    bound = config == "Telemetry"
    origin, *events, source_total, sink_total, end = rows
    with (DATA / "temperature.csv").open() as stream:
        samples = list(csv.DictReader(stream))
    n = len(samples)
    delivered = n if bound else 0
    require(origin["kind"] == "source" and origin["origin"] == "42" and
            source_total["kind"] == "sourceTotal" and int(source_total["total"]) == n and
            sink_total["kind"] == "sinkTotal" and int(sink_total["total"]) == delivered and
            end["kind"] == "finished" and float(end["timeSeconds"]) == 495, "Incomplete observation recording")
    require(params["bridge.app[0].destPort"] == ("3000" if bound else "3001"), "Wrong UDP control")
    for key, expected in {
        "sensor.app[0].generated": n, "modem.app[0].transferred": n,
        "ship.terApp.accepted": n, "ship.terApp.submitted": n, "ship.terApp.completedSuccess": n,
        "ship.terApp.outstanding": 0, "ship.terApp.queued": 0, "station.terApp.handedOff": n,
        "bridge.app[0].submitted": n, "bridge.app[0].socketErrors": n - delivered,
        "shore.app[0].unique": delivered, "shore.app[0].uniquePayloadBytes": 18 * delivered,
        "shore.app[0].received": delivered,
    }.items():
        require(counts[key] == expected, f"{key} expected {expected}, got {counts[key]}")

    tx = bursts(vectors["sensor.wlan[0].radio.transmissionState"], 2)
    rx = bursts(vectors["modem.wlan[0].radio.receptionState"], 3)
    uplinks = bursts(vectors["ship.terRadio.transmitter.transmissionState"], 2)
    shore = bursts(vectors["station.terRadio.transmitter.transmissionState"], 2)
    results = vectors["completion"]
    delays = vectors["shore.app[0].observationDelay"]
    stages = ["sent", "ingress0", "ingress1", "egress1", "ingress2", "egress3"]
    if bound:
        stages.append("received")
    require(len(events) == n * len(stages) and len(delays) == delivered and
            len(tx) == len(rx) == len(uplinks) == len(results) == n, "Unexpected burst or observation count")
    records = []
    for i, sample in enumerate(samples):
        # The recorder observes bytes at each boundary, even across VDE re-encoding.
        ns, value = int(sample["timeNs"]), float(sample["valueC"])
        wire = struct.pack(">BIQQHBBQd", 1, 42, i, ns, 18, 1, 1, i, value).hex()
        group = events[i * len(stages):(i + 1) * len(stages)]
        require([row["kind"] for row in group] == stages and all(row["recordHex"] == wire for row in group),
                f"Unexpected observation or handoff for sequence {i}")
        time = {row["kind"]: float(row["timeSeconds"]) for row in group}
        sent, tx_end = tx[i]
        first, decoded = rx[i]
        uplink, radio_end = uplinks[i]
        confirmed, result = results[i]
        station = time["ingress2"]
        require(ns / 1e9 == time["sent"] == sent < first < decoded == time["ingress0"] ==
                time["ingress1"] == time["egress1"] < uplink < radio_end < station == time["egress3"] and
                0 < station - radio_end < 0.00001 and abs(tx_end - sent - (decoded - first)) < 1e-9,
                f"Unmatched acoustic or VDE burst for sequence {i}")
        # The station also broadcasts bulletins. Only the return burst ending
        # one local VHF flight time before service success can be this ACK.
        ack, = [start for start, finish in shore if station < start and 0 < confirmed - finish < 0.00001]
        require(result == 0 and (not records or records[-1]["confirmed"] < sent), "Ambiguous VDE completion")
        searches = [t for t, _ in vectors["slotSearch"] if decoded <= t <= uplink]
        require(searches, f"Missing VDE slot search for sequence {i}")
        record = dict(seq=i, value=value, sent=sent, txEnd=tx_end, first=first, decoded=decoded, searches=searches,
                      uplink=uplink, station=station, ack=ack, confirmed=confirmed)
        if bound:
            sink, age = delays[i]
            require(station < sink == time["received"] < ack and abs(sink - sent - age) < 1e-9,
                    "Unexpected application delivery or age")
            record["sink"] = sink
        records.append(record)
    require(sum(len(r["searches"]) for r in records) == len(vectors["slotSearch"]), "Unmatched slot search")
    return records


def geography(params, duration):
    bathy = BathymetryGrid.load(DATA / "manifest.json", DATA / "depth.csv", "coruna-e4co-mbar24-east-south-up")
    meta = bathy.manifest
    require(hashlib.sha256((DATA / "depth.csv").read_bytes()).hexdigest() == meta["depthSha256"],
            "Bathymetry extract changed")
    grid = [[round(depth, 2) if kind == "wet" else None for kind, depth in row] for row in bathy.cells]

    def position(node):
        return [float(params[node + ".mobility.initial" + axis].removesuffix("deg"))
                for axis in ("Longitude", "Latitude")]

    origin = position("sensor")
    require(origin == [meta["anchor"]["longitudeDeg"], meta["anchor"]["latitudeDeg"]] and
            params["sensor.mobility.initialAltitude"] == "-15m" and
            params["acousticMedium.propagation.propagationSpeed"] == "1500mps", "Unexpected acoustic geometry")
    bounds = [float(params["chart." + k].removesuffix("deg")) for k in
              ("minLongitude", "minLatitude", "maxLongitude", "maxLatitude")]
    require(bounds == [-8.405, 43.354, -8.362, 43.375] and params["chart.mapImage"] == "coruna-enc" and
            params["chart.epoch"] == "2026-06-14T08:00:00Z", "Unexpected chart or epoch")
    # Local east/south axes at E4CO. The chart spans only a few kilometres.
    lat = math.radians(origin[1])
    e2 = 6.6943799901413165e-3
    k = 1 - e2 * math.sin(lat)**2
    east = math.radians(6378137 * math.cos(lat) / math.sqrt(k))
    south = math.radians(6378137 * (1 - e2) / k**1.5)
    route = []
    ship, modem = [csv.DictReader(params[node + ".mobility.trackData"].splitlines()) for node in ("ship", "modem")]
    for a, b in zip(ship, modem, strict=True):
        require(a["altitude"] == "0" and b == dict(a, altitude="-2"), "Ship and modem tracks diverged")
        t, lon, latitude = (float(a[key]) for key in ("time", "longitude", "latitude"))
        if not route or route[-1][0] < duration:
            route.append([t, lon, latitude, (lon - origin[0]) * east, (origin[1] - latitude) * south])
    if route[-1][0] > duration:
        a, b = route[-2:]
        f = (duration - a[0]) / (b[0] - a[0])
        route[-1] = [duration] + [u + f * (v - u) for u, v in zip(a[1:], b[1:])]
    require(route[0][0] == 0 and route[-1][0] == duration, "Track does not cover the replay")
    for a, b in zip(route, route[1:]):
        bathy.validate_segment((*a[3:], 2), (*b[3:], 2))
    return bathy, dict(route=route, grid=grid, x=meta["originX"], y=meta["originY"], dx=meta["dx"], dy=meta["dy"],
                east=east, south=south, origin=origin, station=position("station"), bounds=bounds)


def position_at(route, time):
    a, b = next((a, b) for a, b in zip(route, route[1:]) if a[0] <= time <= b[0])
    f = (time - a[0]) / (b[0] - a[0])
    return tuple(a[j] + f * (b[j] - a[j]) for j in (3, 4))


def run_scenario(config, mode, network, duration, ini="omnetpp.ini"):
    with TemporaryDirectory() as name:
        run = subprocess.run(["ardora", "--" + mode, "-u", "Cmdenv", "-f", ini, "-c", config, "-r", "0",
                              "--result-dir=" + name], cwd=HERE, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True)
        if run.returncode:
            raise SystemExit(run.stdout)
        params, counts, vectors = read_results(Path(name), config, run.stdout, network, duration)
        with (Path(name) / f"{config}-0.csv").open() as stream:
            return params, counts, vectors, list(csv.DictReader(stream))


def simulate(config, mode):
    params, counts, vectors, rows = run_scenario(config, mode, "CorunaTelemetry", 495)
    records = trace(rows, config, params, counts, vectors)
    print(f"{config} · {len(records)} confirmed · {sum('sink' in r for r in records)} delivered")
    bathy, scene = geography(params, 495)
    for r in records:
        x, y = position_at(scene["route"], r["sent"])
        bathy.validate_segment((0, 0, 15), (x, y, 2))
        distance = math.hypot(13, x, y)
        require(abs(distance - 1500 * (r["first"] - r["sent"])) < .1, "Radio delay disagrees with the track")
    return records, scene


def embed(page, scene, check):
    chart = CHART.read_bytes()
    require(hashlib.sha256(chart).hexdigest() == "3d02e83c26174db14dc3ea11ca8e5deaf0321098d272f61a6dc86103699936fc",
            "Check chart provenance and registration")
    saved = page.read_text()
    start, rest = saved.split("<!-- BEGIN RUN -->")
    _, end = rest.split("<!-- END RUN -->")
    encoded = json.dumps(scene, separators=(",", ":"), allow_nan=False)
    updated = (start + '<!-- BEGIN RUN -->\n<script type="application/json" id="run">' + encoded +
               '</script>\n<img hidden id="raster" alt="" src="data:image/png;base64,' +
               base64.b64encode(chart).decode() + '">\n<!-- END RUN -->' + end)
    if check:
        require(updated == saved, "Recorded data differs. Inspect the runs before regenerating.")
    else:
        page.write_text(updated)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare the bundled replay with fresh runs")
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    args = parser.parse_args()
    records, scene = simulate("Telemetry", args.mode)
    control, other = simulate("UnboundPort", args.mode)
    require(scene == other and control == [{k: v for k, v in r.items() if k != "sink"} for r in records],
            "UnboundPort changed something besides final UDP delivery")
    scene["records"] = records
    embed(REPLAY, scene, args.check)


if __name__ == "__main__":
    main()
