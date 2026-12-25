#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run Arrival and refresh the self-contained replay from that run's results."""

import argparse
import base64
import csv
from datetime import datetime
import json
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
REPLAY = HERE / "replay.html"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read_run(results, log):
    """Use the instantiated parameters so the browser follows the same chart and track."""
    params, scalars = {}, {}
    run_id = None
    sca, = results.glob("*.sca")
    for line in sca.read_text().splitlines():
        if line.startswith("run "):
            run_id = line.split()[1]
        elif line.startswith(("par CorunaArrival.", "scalar CorunaArrival.")):
            kind, module, key, value = line.split(maxsplit=3)
            name = module.removeprefix("CorunaArrival.") + "." + key
            if kind == "scalar":
                if key in ("requestsSubmitted", "requestsSucceeded"):
                    scalars[name] = float(value)
            else:
                # The scalar writer quotes NED string literals a second time.
                params[name] = json.loads(json.loads(value)) if value.startswith('"\\"') else value
    require(run_id and f"Assigned runID={run_id}" in log and "Simulation time limit reached" in log,
            "Incomplete run or mismatched application log")
    epoch = datetime.fromisoformat(params["chart.epoch"]).timestamp()
    require(epoch == int(params["ship.utcEpochSeconds"]) == int(params["shore.utcEpochSeconds"]),
            "The chart and stations must share a UTC epoch")
    with (results / "Arrival-0.csv").open() as stream:
        header, *records, end = csv.reader(stream)
    require(header[:3] == ["RUN", "1", run_id] and end[0] == "COMPLETE", "Incomplete AIS recording")
    ticks = 10 ** -int(header[3])
    duration = int(end[1]) / ticks
    track = [[float(row["time"]), float(row["latitude"]), float(row["longitude"])]
             for row in csv.DictReader(params["ship.mobility.trackData"].splitlines())]
    require(track[0][0] == 0 and track[-1][0] < duration and
            all(a[0] < b[0] for a, b in zip(track, track[1:])), "Expected a timed track ending with a stop")
    stations = {r[2]: r[1] for r in records if r[0] == "STATION"}
    fixes = []
    for row in records:
        if row[0] != "DELIVERY" or row[3] not in ("1", "2", "3"):
            continue
        require(row[1] == stations["CorunaArrival.shore"] and row[2] == params["ship.mmsi"],
                "Unexpected AIS endpoint")
        channel = {"161975000": "A", "162025000": "B"}[row[4]]
        lat, lon, speed, course = map(int, row[8:12])
        require(abs(lat) <= 54000000 and abs(lon) <= 108000000, "Missing vessel position")
        fixes.append([int(row[7]) / ticks, round(lat / 600000, 7), round(lon / 600000, 7),
                      speed / 10 if speed < 1023 else None, course / 10 if course < 3600 else None,
                      channel, int(row[3])])
    require(fixes and fixes[-1][3] == 0, "Missing final stationary report")

    def event(node, text):
        prefix = rf"^\[([\d.]+)\|CorunaArrival\.{node}\.terApp\] "
        matches = re.findall(prefix + re.escape(text) + "$", log, re.M)
        require(len(matches) == 1, f"Missing or duplicate event at {node} for {text}")
        return float(matches[0])

    messages = []
    for sender, receiver in [("ship", "shore"), ("shore", "ship")]:
        app = sender + ".terApp."
        payload = params[app + "payload"]
        size = len(payload.encode())
        require(params[app + "acknowledgment"] == "true" and params[app + "payloadBytes"] == "-1" and
                scalars[app + "requestsSubmitted"] == scalars[app + "requestsSucceeded"] == 1,
                f"Expected one successful acknowledged text message from {sender}")

        sent = event(sender, f"Submitted VDE request 1 to {params[receiver + '.mmsi']}, {size} bytes")
        received = event(receiver, f"Received VDE short data from {params[sender + '.mmsi']}, {size} bytes")
        confirmed = event(sender, "VDE request 1 completed with result 0")
        require(sent < received < confirmed <= duration, "Unexpected order of VDE events")
        messages.append(dict(sender=sender, text=payload, size=size, submitted=sent,
                             received=received, confirmed=confirmed))

    def degrees(key):
        return float(params[key].removesuffix("deg"))

    bounds = [degrees("chart." + edge) for edge in ("minLongitude", "minLatitude", "maxLongitude", "maxLatitude")]
    shore = [degrees("shore.mobility.initial" + axis) for axis in ("Latitude", "Longitude")]
    # The chart, landmarks and attribution in the HTML refer to this IHM GetMap response.
    require(params["chart.mapImage"] == "coruna-enc" and bounds == [-8.405, 43.354, -8.362, 43.375],
            "Chart registration differs from images/README.md")
    return dict(epoch=params["chart.epoch"], duration=duration, name=params["ship.reporting.vesselName"],
                mmsi=params["ship.mmsi"], shore=shore, bounds=bounds, track=track, fixes=fixes, messages=messages)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if the saved replay differs")
    args = parser.parse_args()
    with TemporaryDirectory() as directory:
        run = subprocess.run(["ardora", "--release", "-u", "Cmdenv", "-c", "Arrival", "-r", "0",
                              "--result-dir=" + directory], cwd=HERE, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True)
        if run.returncode:
            raise SystemExit(run.stdout)
        data = read_run(Path(directory), run.stdout)
    print(f"{len(data['fixes'])} Class A positions at shore over {data['duration']:g} s")
    for message in data["messages"]:
        print(message)
    png = base64.b64encode((HERE / "images/coruna-enc.png").read_bytes()).decode()
    saved = REPLAY.read_text()
    start, rest = saved.split("<!-- BEGIN RUN -->")
    _, end = rest.split("<!-- END RUN -->")
    encoded = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("<", r"\u003c")
    html = (start + '<!-- BEGIN RUN -->\n<script type="application/json" id="run">' + encoded +
            '</script>\n<img hidden id="raster" alt="" src="data:image/png;base64,' + png +
            '">\n<!-- END RUN -->' + end)
    if args.check:
        require(saved == html, "The bundled chart or run differs. Regenerate with python3 replay.py")
    else:
        REPLAY.write_text(html)


if __name__ == "__main__":
    main()
