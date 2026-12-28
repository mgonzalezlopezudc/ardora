#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run The Silent Line, check each receiver, and refresh the offline replay."""

import argparse
import base64
import csv
from decimal import Decimal
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
REPLAY = HERE / "replay.html"
SCENE = HERE.parents[2] / "images/maps/silentline.jpg"
CHART = HERE / "doc/deliveries.svg"
CONFIGS = {"Short": 17, "Long": 17, "WestOnly": 1, "EastOnly": 1, "Beyond": 1}
FILTER = """
(type =~ parameter AND (name =~ initial? OR name =~ propagationSpeed OR name =~ snirThreshold*
    OR name =~ updateFromDisplayString OR name =~ localPort OR name =~ destPort)) OR
(type =~ histogram AND name =~ "minSnir:histogram") OR
(type =~ scalar AND (name =~ "packetDropIncorrectlyReceived:count" OR
    (module =~ "**.app[*]" AND name =~ "packet*:count"))) OR
(type =~ vector AND (name =~ "receptionState:vector" OR name =~ "transmissionState:vector" OR
    (module =~ "**.app[*]" AND name =~ "packet*:vector(packetBytes)")))
"""


def require(condition, message):
    if not condition:
        raise ValueError(message)


def milliseconds(seconds):
    value = Decimal(seconds) * 1000
    require(value == int(value), f"Unexpected sub-millisecond timestamp {seconds}")
    return int(value)


def read_runs(folder, config):
    directory = folder / config
    log = (folder / f"{config}.log").read_text()
    count = CONFIGS[config]
    require(log.count("Simulation time limit reached -- at t=5s,") == count,
            f"{config} did not finish {count} runs at 5 s")
    results = folder / f"{config}.csv"
    subprocess.run(["opp_scavetool", "export", "-F", "CSV-R", "-f", FILTER, "-o", results,
                    *directory.glob("*.sca"), *directory.glob("*.vec")], check=True)
    records = {}
    with results.open(newline="") as stream:
        for row in csv.DictReader(stream):
            run = records.setdefault(row["run"], {})
            key = row["module"].removeprefix("SilentLine.") + "." + row["name"]
            if row["type"] == "runattr":
                run[row["attrname"]] = row["attrvalue"]
            elif row["type"] in ("param", "scalar"):
                run[key] = row["value"]
            elif row["type"] == "histogram":
                run[key] = (int(row["count"]), float(row["min"]), float(row["max"]))
            elif row["type"] == "vector":
                run[key] = list(zip(map(milliseconds, row["vectime"].split()),
                                    map(int, row["vecvalue"].split()), strict=True))
    require(sorted(int(r["runnumber"]) for r in records.values()) == list(range(count)),
            f"Missing or duplicated runs in {config}")
    for identity, run in records.items():
        require(f"Assigned runID={identity}\n" in log and run["configname"] == config
                and run["network"] == "ardora.showcases.underwater.silentline.SilentLine"
                and run["seedset"] == "1", f"Unexpected run {identity}")
    return sorted(records.values(), key=lambda run: int(run["runnumber"]))


def check_run(data):
    config, number = data["configname"], int(data["runnumber"])
    sweep = config in ("Short", "Long")
    paired = sweep or config == "Beyond"
    lag = (number - 8) * 200 if sweep else (2000 if paired else 0)
    size = 37 if config == "Short" else 137
    # 50 ms preamble, 96 physical header bits, then 51 bytes of headers and the payload at 8 kb/s.
    duration = 50 + 12 + 51 + size
    where = f"{config} #{number}"

    def expect(name, expected):
        require(data[name] == expected, f"{where} {name}: expected {expected}, got {data[name]}")

    expect("radioMedium.propagation.propagationSpeed", "1500mps")
    if sweep:
        expect("iterationvars", f"$lag={lag}")
    for i, name in enumerate(["west", *(f"station[{j}]" for j in range(9)), "east"]):
        expect(name + ".mobility.initialX", f"{300 * i}m")
        expect(name + ".mobility.initialY", "0m")
        expect(name + ".mobility.initialZ", "-400m")
        expect(name + ".mobility.updateFromDisplayString", "false")
        expect(name + ".wlan[0].radio.receiver.snirThreshold", "20dB")
        expect(name + ".wlan[0].radio.receiver.snirThresholdMode", '"min"')

    tx = []
    for side, name in enumerate(("west", "east")):
        app = name + ".app[0]."
        expect(app + "destPort", str(5000 + side))
        on = paired or config == name.capitalize() + "Only"
        start = 200 + max(0, lag if side else -lag)
        expect(app + "packetSent:count", str(int(on)))
        expect(app + "packetSent:vector(packetBytes)", [(start, size)] if on else [])
        key = name + ".wlan[0].radio.transmissionState:vector"
        # The radio changes mode at both ends of a transmission.
        expect(key, [(start, 1), (start, 2), (start + duration, 1), (start + duration, 0)] if on else [])
        tx.append([data[key][1][0], data[key][2][0]] if on else None)

    deliveries, states = [], []
    for station in range(1, 10):
        prefix = f"station[{station - 1}]."
        # The flight time increases by 200 ms per interval going east for West,
        # and decreases by the same amount for East.
        arrivals = [burst[0] + flight if burst else None
                    for burst, flight in zip(tx, (station * 200, (10 - station) * 200))]
        starts = sorted(t for t in arrivals if t is not None)
        overlap = paired and starts[1] - starts[0] < duration
        intervals = [(0, 1)]  # IDLE
        if overlap and starts[0] != starts[1]:
            # One attempt, followed by the tail of the other signal (BUSY).
            intervals += [(starts[0], 3), (starts[0] + duration, 2), (starts[1] + duration, 1)]
        else:
            for t in sorted(set(starts)):
                intervals += [(t, 3), (t + duration, 1)]
        radio = prefix + "wlan[0].radio.receptionState:vector"
        expect(radio, intervals)
        states.append(data[radio])
        # Only attempted frames reach the MAC. The histogram stores linear ratios.
        count, low, high = data[prefix + "wlan[0].radio.minSnir:histogram"]
        require(count == len(starts) - int(overlap) and (high < 100 if overlap else low > 100),
                f"{where} station {station}: unexpected attempt count or minimum SNIR")
        expect(prefix + "wlan[0].mac.packetDropIncorrectlyReceived:count", str(int(overlap)))
        received = []
        for side, arrival in enumerate(arrivals):
            app = prefix + f"app[{side}]."
            delivered = arrival is not None and not overlap
            expect(app + "localPort", str(5000 + side))
            expect(app + "packetReceived:count", str(int(delivered)))
            key = app + "packetReceived:vector(packetBytes)"
            expect(key, [(arrival + duration, size)] if delivered else [])
            received.append(data[key][0][0] if data[key] else None)
        deliveries.append(received)
    return dict(config=config, run=number, tx=tx, deliveries=deliveries, states=states)


def collect(folder):
    replay = []
    for config in CONFIGS:
        runs = [check_run(data) for data in read_runs(folder, config)]
        if config in ("Short", "Long"):
            replay.extend(runs)
        print(f"{config}: verified {len(runs)} runs at all nine stations")
    return replay


def chart(runs):
    """Each row compares the same offset at both payload sizes."""
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 840 578" role="img" aria-labelledby="title">',
             '<title id="title">Packets delivered at each station in all 34 runs</title>',
             '<rect width="840" height="578" rx="12" fill="#071d30"/>',
             '<g font-family="system-ui, sans-serif" font-size="16" text-anchor="middle" fill="#effaff">']
    for x, label in [(203, "37 bytes  ·  150 ms"), (637, "137 bytes  ·  250 ms")]:
        parts.append(f'<text x="{x}" y="35" font-size="21" font-weight="600">{label}</text>')
        for station in range(9):
            parts.append(f'<text x="{x + (station-4)*38}" y="70">{station+1}</text>')
    parts.append('<text x="420" y="46">Sender delay</text><text x="420" y="69">(ms)</text>')
    for n in range(17):
        y = 95 + n * 25
        lag = (n - 8) * 200
        label = "Together" if not lag else ("East " if lag > 0 else "West ") + str(abs(lag))
        if n % 2 == 0:
            parts.append(f'<rect x="18" y="{y-12}" width="804" height="24" rx="5" fill="#102d43"/>')
        parts.append(f'<text x="420" y="{y+5}">{label}</text>')
    for run in runs:
        left = 51 if run["config"] == "Short" else 485
        y = 95 + run["run"] * 25
        for i, pair in enumerate(run["deliveries"]):
            x = left + 38 * i
            if pair == [None, None]:
                parts.append(f'<path d="M{x-5} {y-5}l10 10m0 -10l-10 10" stroke="#ff9792" stroke-width="3"/>')
            else:
                parts.append(f'<circle cx="{x}" cy="{y}" r="4" fill="#51e4d3"/>')
    parts += ['<circle cx="221" cy="548" r="4" fill="#51e4d3"/>',
              '<text x="310" y="553">Both delivered</text>',
              '<path d="M451 543l10 10m0 -10l-10 10" stroke="#ff9792" stroke-width="3"/>',
              '<text x="552" y="553">Neither delivered</text>', '</g>', '</svg>']
    return "\n".join(parts) + "\n"


def embed(html, runs):
    def replace(text, start, end, content):
        left, rest = text.split(start)
        _, right = rest.split(end, 1)
        return left + start + content + end + right

    html = replace(html, '<script id="runs" type="application/json">', "</script>",
                   json.dumps(runs, separators=(",", ":")))
    return replace(html, 'src="data:image/jpeg;base64,', '"', base64.b64encode(SCENE.read_bytes()).decode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare without rewriting the replay")
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    args = parser.parse_args()
    with TemporaryDirectory() as work:
        folder = Path(work)
        for config in CONFIGS:
            with (folder / f"{config}.log").open("w") as log:
                result = subprocess.run(["ardora", "--" + args.mode, "-u", "Cmdenv", "-c", config,
                                         "--result-dir=" + str(folder / config)], cwd=HERE,
                                        stdout=log, stderr=subprocess.STDOUT)
            if result.returncode:
                raise SystemExit((folder / f"{config}.log").read_text()[-3000:])
        runs = collect(folder)
    original = REPLAY.read_text()
    updated = embed(original, runs)
    if args.check:
        require(original == updated, "Stale replay. Regenerate with replay.py")
        require(CHART.read_text() == chart(runs), "Stale delivery map. Regenerate with replay.py")
        print("Replay and delivery map match all 34 sweep runs. All three controls passed.")
    else:
        REPLAY.write_text(updated)
        CHART.write_text(chart(runs))


if __name__ == "__main__":
    main()
