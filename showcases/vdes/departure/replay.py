#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build the offline departure replay from two matched ARDORA recordings."""

import argparse
import csv
from datetime import datetime
import hashlib
import json
import math
from functools import reduce
from operator import xor
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2]))
from showcases.underwater.coruna.replay import BathymetryGrid, DATA, bursts, embed, read_results, require

DURATION = 960
NETWORK = "CorunaDeparture"
CHANNEL = {"161975000": "A", "162025000": "B"}


def geography(params, vectors):
    grid = BathymetryGrid.load(DATA / "manifest.json", DATA / "depth.csv", "coruna-e4co-mbar24-east-south-up")
    meta = grid.manifest
    recorded = json.loads(params["depth.manifest"])
    require(meta["units"] == "m" and meta["verticalDatum"].endswith("(SRVH)") and
            all(f'{key}: "{meta[key]}"' in recorded for key in ("frameId", "units", "verticalDatum")),
            "The depth frame, units or vertical datum changed")
    require(hashlib.sha256(params["depth.depthData"].encode()).hexdigest() == meta["depthSha256"] and
            meta["depthSha256"] in params["depth.manifest"], "Unexpected simulation bathymetry")
    bounds = [float(params["chart." + k].removesuffix("deg")) for k in
              ("minLongitude", "minLatitude", "maxLongitude", "maxLatitude")]
    require(bounds == [-8.405, 43.354, -8.362, 43.375] and params["chart.mapImage"] == "coruna-enc",
            "Check the chart extent against the IHM GetMap request")
    station = [float(params["shore.mobility.initial" + k].removesuffix("deg")) for k in ("Longitude", "Latitude")]
    route = [[int(r["time"]), float(r["longitude"]), float(r["latitude"])]
             for r in csv.DictReader(params["ship.mobility.trackData"].splitlines())]
    require(route[0][0] == 0 and route[-1][0] == DURATION and all(a[0] < b[0] for a, b in zip(route, route[1:])),
            "Track must span the run")
    samples = vectors["depth.bottomDepth"]
    require([t for t, _ in samples] == list(range(DURATION)), "Incomplete depth trace")

    # Project the two axes separately. The source window retains the original
    # 16 m World Mercator sample spacing, scaled at the manifest anchor.
    lon0, lat0 = (meta["anchor"][k] for k in ("longitudeDeg", "latitudeDeg"))
    e = math.sqrt(6.6943799901413165e-3)

    def north(lat):
        phi = math.radians(lat)
        return math.asinh(math.tan(phi)) - e * math.atanh(e * math.sin(phi))

    def local(lon, lat):
        unit = 6378137 * grid.dx / 16
        return unit * math.radians(lon - lon0), unit * (north(lat0) - north(lat))

    # Check every crossed cell, then compare the independently sampled short
    # chart legs with the actual great-circle mobility observations.
    for (ta, xa, ya), (tb, xb, yb) in zip(route, route[1:]):
        grid.validate_segment((*local(xa, ya), 0), (*local(xb, yb), 0))
        for t in range(ta, tb):
            f = (t - ta) / (tb - ta)
            kind, z = grid.lookup(*local(xa + f * (xb - xa), ya + f * (yb - ya)))
            require(kind == "wet" and abs(samples[t][1] - z) < 1e-5, f"Depth mismatch at {t}s")
    # Pixel edges for the map overlay. Mercator scale varies by less than
    # one chart pixel across this small window. Preserve missing cells.
    x0, y0 = local(bounds[0], bounds[3])
    x1, y1 = local(bounds[2], bounds[1])
    window = [(grid.min_x - x0) / (x1 - x0), (grid.min_y - y0) / (y1 - y0),
              grid.dx * grid.nx / (x1 - x0), grid.dy * grid.ny / (y1 - y0)]
    cells = [[round(z, 2) if kind == "wet" else None for kind, z in row] for row in grid.cells]
    return dict(bounds=bounds, station=station, route=route, depths=[z for _, z in samples], window=window,
                cells=cells, credit={k: meta[k] for k in ("abstract", "lineage", "accessConstraints")})


def read_ais(path, run_id, source, receiver):
    with path.open() as stream:
        header, *rows, end = csv.reader(stream)
    require(header[:3] == ["RUN", "1", run_id] and header[4:7] == ["0", source, receiver] and
            end == ["COMPLETE", str(DURATION * 10 ** -int(header[3]))], "Incomplete or unrelated AIS trace")
    return rows, 10 ** -int(header[3])


def received_levels(path, counts, shore):
    """This gauge uses single-sentence AIS Message 8, DAC 001, FI 31."""
    sentences = path.read_bytes().splitlines()
    require(len(sentences) == counts["logbook.emittedSentences"] == sum(r[0] == "DELIVERY" for r in shore),
            "Incomplete NMEA recording")
    levels = []
    for line in sentences:
        body, checksum = line[1:].split(b"*")
        require(line.startswith(b"!AIVDM,1,1,") and reduce(xor, body) == int(checksum, 16), "Bad AIS sentence")
        channel, payload, fill = body.split(b",")[4:]
        if payload.startswith(b"8"):
            bits = "".join(f"{n - (56 if n >= 96 else 48):06b}" for n in payload)
            require(len(bits) == 360 and fill == b"0" and int(bits[40:50], 2) == 1 and int(bits[50:56], 2) == 31,
                    "Expected the weather application in Message 8")
            levels.append((channel.decode(), int(bits[116:122], 2), int(bits[201:213], 2) - 1000))
    return levels


def exchange(log, params, counts, vectors, sender, receiver):
    def event(node, message):
        pattern = rf"^\[([\d.]+)\|{NETWORK}\.{node}\.terApp\] " + re.escape(message) + "$"
        time, = re.findall(pattern, log, re.M)
        return float(time)

    def transmission(node, arrival):
        # The shore radio also sends bulletins. Match the end of the actual
        # burst to the application event within one harbour flight time.
        states = vectors[node + ".terRadio.transmitter.transmissionState"]
        start, = [a for a, b in bursts(states, 2) if 0 < arrival - b < 0.00001]
        return start

    app = sender + ".terApp."
    text = params[app + "payload"]
    size = len(text.encode())
    require("<" not in text and params[app + "payloadBytes"] == "-1" and params[app + "acknowledgment"] == "true"
            and counts[app + "requestsSubmitted"] == counts[app + "requestsSucceeded"] == 1,
            "Expected one acknowledged text per direction")
    submit = event(sender, f"Submitted VDE request 1 to {params[receiver + '.mmsi']}, {size} bytes")
    received = event(receiver, f"Received VDE short data from {params[sender + '.mmsi']}, {size} bytes")
    confirmed = event(sender, "VDE request 1 completed with result 0")
    tx, ack = transmission(sender, received), transmission(receiver, confirmed)
    require(submit <= tx < received < ack < confirmed, "VDE exchange out of order")
    return dict(sender=sender, text=text, submit=submit, tx=tx, received=received, ack=ack, confirmed=confirmed)


def recording(directory, config, log):
    params, counts, vectors = read_results(directory, config, log, NETWORK, DURATION)
    run_id, = re.findall(r"^Assigned runID=(\S+)$", log, re.M)
    require("configuration entries had no effect" not in log, "Unused configuration")
    epoch = int(datetime.fromisoformat(params["chart.epoch"]).timestamp())
    require(all(int(params[node + "." + k]) == epoch for node in ("ship", "shore")
                for k in ("utcEpochSeconds", "aisApp.epochSeconds")), "Station clocks disagree")
    ship, ticks = read_ais(directory / f"{config}-0.csv", run_id, "ship", "shore")
    shore, other_ticks = read_ais(directory / "shore.csv", run_id, "shore", "ship")
    require(ticks == other_ticks, "Different recording precision")
    fixes = [[int(r[7]) / ticks, int(r[9]) / 600000, int(r[8]) / 600000, int(r[10]) / 10]
             for r in ship if r[0] == "DELIVERY" and r[3] in ("1", "2", "3")]
    require(len(fixes) == 141 and all(r[2] == params["ship.mmsi"] for r in ship if r[0] == "DELIVERY"),
            "Unexpected position workload")
    messages = [exchange(log, params, counts, vectors, a, b) for a, b in (("ship", "shore"), ("shore", "ship"))]

    submitted = re.findall(r"^\[([\d.]+)\|CorunaDeparture\.shore\.aisApp\] FI31 sample=(\d+) bytes=38$", log, re.M)
    denied, = re.findall(r"^\[([\d.]+)\|CorunaDeparture\.shore\.aisApp\] Harbour report rejected with AIS result 7$",
                         log, re.M)
    admissions = [r for r in shore if r[0] == "ADMISSION" and r[3] == "8"]
    deliveries = [r for r in shore if r[0] == "DELIVERY" and r[3] == "8"]
    require(len(admissions) == len(deliveries) == 5 and len(submitted) == 6 and
            submitted[-1][0] == denied == "925" and counts["shore.aisApp.failed"] == 1,
            "Expected five delivered levels and a final no-access result")
    transmissions = {(r[2], r[4], r[5]): int(r[6]) / ticks for r in shore if r[0] == "TX"}
    reports = []
    received_levels_cm = received_levels(directory / "received.nmea", counts, shore)
    for (pub, sample), a, r, (channel, minute, cm) in zip(submitted[:-1], admissions, deliveries,
                                                          received_levels_cm, strict=True):
        tx = int(a[5]) / ticks
        end = transmissions[a[1], a[4], a[5]]
        received = int(r[7]) / ticks
        require(a[2] == r[2] == params["shore.mmsi"] and a[4] == r[4] and
                int(sample) <= float(pub) <= tx < end < received <= end + .00001 and received < float(denied),
                "Unmatched FI 31 transmission")
        require(channel == CHANNEL[r[4]] and minute == (epoch + int(sample)) // 60 % 60 and -1000 <= cm <= 3000,
                "Check the received sample minute, level and channel")
        reports.append(dict(sample=int(sample), submit=float(pub), tx=tx, end=end,
                            received=received, channel=channel, cm=cm))

    # Rejections do not emit weatherAge. Check accepted levels and their UTC
    # minutes against the decoded application log and the independent radio trace.
    accepted = re.findall(r"^\[([\d.]+)\|CorunaDeparture\.ship\.aisApp\] FI31 received sampleUtc=(\d+) "
                          r".* level (-?\d+) cm$", log, re.M)
    limit = int(params["ship.aisApp.maxWeatherAge"].removesuffix("s"))
    expected = [r for r in reports if r["received"] - r["sample"] <= limit]
    require(limit == {"OneMinute": 60, "ExtraSecond": 61}[config] and
            len(expected) == counts["ship.aisApp.weatherAccepted"] == len(accepted) == (4 if limit == 60 else 5)
            and counts["ship.aisApp.weatherStale"] == len(reports) - len(accepted), "Wrong age decision")
    for (when, utc, cm), (t, age), r in zip(accepted, vectors["ship.aisApp.weatherAge"], expected, strict=True):
        require(float(when) == t == r["received"] and int(utc) - epoch == r["sample"] and
                abs(t - r["sample"] - age) < 1e-9 and int(cm) == r["cm"], "Decoded observation disagrees")
    beacon, = [int(r[7]) / ticks for r in shore if r[0] == "DELIVERY" and r[3] == "21"]
    scene = dict(duration=DURATION, epoch=epoch, name=params["ship.reporting.vesselName"], fixes=fixes,
                 messages=messages, reports=reports, denied=float(denied), beacon=beacon, **geography(params, vectors))
    print(f"{config}: {len(fixes)} fixes, {len(accepted)} accepted levels, {len(scene['depths'])} depths")
    return scene, {float(t) for t, _, _ in accepted}, (directory / "received.nmea").read_bytes()


def simulate(config, mode):
    with TemporaryDirectory() as name:
        run = subprocess.run(["ardora", "--" + mode, "-u", "Cmdenv", "-c", config, "-r", "0",
                              "--result-dir=" + name], cwd=HERE, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True)
        if run.returncode:
            raise SystemExit(run.stdout)
        return recording(Path(name), config, run.stdout)


def compare(first, second):
    scene, strict, sentences = first
    other, relaxed, control = second
    require(scene == other and sentences and sentences == control, "The two runs differ before age filtering")
    for report in scene["reports"]:
        t = report["received"]
        require(t in relaxed, "Missing accepted level in ExtraSecond")
        report["accepted60"] = t in strict
    require([r["accepted60"] for r in scene["reports"]] == [False, True, True, True, True],
            "The first report must be the only disagreement")
    return scene


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare fresh runs to the bundled replay")
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    args = parser.parse_args()
    scene = compare(simulate("OneMinute", args.mode), simulate("ExtraSecond", args.mode))
    embed(HERE / "replay.html", scene, args.check)


if __name__ == "__main__":
    main()
