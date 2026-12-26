#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the four field showcases, verify their controls and refresh the offline atlas."""

import argparse
import base64
import csv
from datetime import datetime
import json
import math
from pathlib import Path
import re
import struct
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
DATA = HERE / "data"
SITES = json.loads((DATA / "sites.json").read_text())
HEADER = struct.Struct(">BIQQH")


def require(ok, message):
    if not ok:
        raise ValueError(message)


class Run:
    def __init__(self, path, config, network, seed, duration):
        self.path = path
        self.config = config
        self.log = (path / "log").read_text()
        self.params, self.counts, self.vectors = {}, {}, {}
        sca, = path.glob("*.sca")
        attrs = {}
        for line in sca.read_text().splitlines():
            if line.startswith("run "):
                self.id = line.split()[1]
            elif line.startswith("attr "):
                _, key, value = line.split(maxsplit=2)
                attrs[key] = value
            elif line.startswith((f"par {network} ", f"par {network}.", f"scalar {network}.")):
                kind, module, key, value = line.split(maxsplit=3)
                field = key if module == network else module.removeprefix(network + ".") + "." + key
                if kind == "par":
                    self.params[field] = json.loads(json.loads(value)) if value.startswith('"\\"') else value
                elif not key.startswith('"'):
                    self.counts[field] = float(value)
        require(attrs["configname"] == config and attrs["network"] == "ardora.showcases.field." + network
                and attrs["runnumber"] == "0" and attrs["seedset"] == str(seed)
                and f"Assigned runID={self.id}" in self.log and "<!> Warning:" not in self.log
                and f"Simulation time limit reached -- at t={duration}s" in self.log, f"{config}: check {path}/log")
        vec, = path.glob("*.vec")
        names = {}
        with vec.open() as stream:
            require(next(line for line in stream if line.startswith("run ")).strip() == "run " + self.id,
                    f"{config}: unrelated vectors")
            for line in stream:
                if line.startswith("vector "):
                    _, number, module, key, columns = line.split()
                    require(columns == "ETV", "Expected event, time and value")
                    name = module.removeprefix(network + ".") + "." + key.split(":")[0]
                    self.vectors[name] = []
                    names[number] = name
                elif line[:1].isdigit():
                    number, _, time, value = line.split()
                    self.vectors[names[number]].append((float(time), float(value)))

    def expect(self, **expected):
        for key, value in expected.items():
            require(self.counts[key] == value, f"{self.config} {key}: got {self.counts[key]}, expected {value}")

    def check_diagram(self, *stations, project=False):
        # StationaryMobility can read the canvas again on every Qtenv refresh,
        # even if it ignored the canvas during initialization.
        for node in stations:
            for flag in ("initFromDisplayString", "updateFromDisplayString"):
                require(self.params[f"{node}.mobility.{flag}"] == "false",
                        f"{self.config}: {flag} must be off for {node}")
            require(self.params[f"{node}.mobility.updateDisplayString"] == ("true" if project else "false"),
                    f"{self.config}: wrong canvas projection setting for {node}")

    def bursts(self, radio, until):
        result, start = [], None
        for t, state in self.vectors[radio + ".transmissionState"]:
            if t > until:
                break
            if state == 2:
                require(start is None, "Overlapping transmissions on " + radio)
                start = t
            elif start is not None:
                result.append([start, t])
                start = None
        require(start is None, "Unfinished transmission on " + radio)
        return result

    def observation(self, source, path, duration):
        # One version-1 record. Check identity and bytes at *every* handoff.
        with (self.path / "records.csv").open() as stream:
            rows = list(csv.DictReader(stream))
        delivered = int("received" in path)
        expected = ["source", *path, "sourceTotal", "sinkTotal", "finished"]
        require([r["kind"] for r in rows] == expected and rows[-3]["total"] == "1"
                and int(rows[-2]["total"]) == delivered and float(rows[-1]["timeSeconds"]) == duration,
                f"{self.config}: unexpected record path or totals")
        wire = bytes.fromhex(rows[1]["recordHex"])
        payload = self.params[source + ".app[0].payload"]
        station = int(self.params[source + ".app[0].sourceId"])
        start = float(rows[1]["timeSeconds"])
        require(HEADER.unpack_from(wire) == (1, station, 0, round(start * 1e9), len(payload.encode()))
                and wire[HEADER.size:] == payload.encode(), "Unexpected origin, sequence, timestamp or payload")
        times = {}
        for r in rows[1:-3]:
            require(bytes.fromhex(r["recordHex"]) == wire, "Changed observation")
            times[r["kind"]] = float(r["timeSeconds"])
        require(list(times.values()) == sorted(times.values()), "Noncausal record path")
        return times


def canyon(run):
    run.check_diagram("ms1", "relay", "ms2")
    month = run.config.removesuffix("Window")
    sites = SITES["canyon"][month]
    require(run.params["relay.mobility.initialLatitude"] == "36.7908deg"
            and run.params["relay.mobility.initialLongitude"] == "-121.874deg"
            and run.params["relay.mobility.initialAltitude"] == "-100m", "Wrong relay location")
    for node, site in sites.items():
        pixel = [round(x * size) for x, size in zip(site["xy"], (1100, 528))]
        require([int(run.params[node + axis]) for axis in "XY"] == pixel, "Wrong map position for " + node)
        for axis, value in [("Latitude", site["lat"]), ("Longitude", site["lon"]), ("Altitude", 65-site["depth"])]:
            actual = run.params[f"{node}.mobility.initial{axis}"]
            require(math.isclose(float(actual.removesuffix("deg").removesuffix("m")), value), "Wrong mooring")
    run.expect(**{"ms1.app[0].generated": 1, "relay.app[0].accepted": 1,
                  "relay.app[0].submitted": 1, "ms2.app[0].unique": 1})
    t = run.observation("ms1", ["sent", "ingress0", "egress0", "received"], 2300)
    tx = []
    for node, begin, end in [("ms1", "sent", "ingress0"), ("relay", "egress0", "received")]:
        burst, = run.bursts(node + ".wlan[0].radio", 2300)
        require(t[begin] == burst[0] < burst[1] < t[end], "Check acoustic hop at " + node)
        tx.append(burst)
    (_, wait), = run.vectors["relay.app[0].queueWait"]
    require(math.isclose(wait, t["egress0"]-t["ingress0"], abs_tol=1e-8), "Wrong waiting time")
    a, b = [datetime.fromisoformat(sites[n]["detected"]) for n in ("ms1", "ms2")]
    deadline = (b-a).total_seconds()
    queued = run.config.endswith("Window")
    require(t["sent"] == 1 and deadline == (1532 if month == "January" else 2277)
            and (t["egress0"] == (1801 if queued else t["ingress0"])) and
            ((t["received"]-t["sent"] < deadline) == (run.config != "JanuaryWindow")), "Wrong camera result")
    return dict(times=t, tx=tx, wait=wait, deadline=deadline, month=month)


def reef(run):
    run.check_diagram("source", "relayA", "relayB", "sink", project=True)
    west, south, east, north = SITES["heron"]
    sx, sy = map(float, run.params["projection.viewScale"].split())
    ox, oy = map(float, run.params["projection.viewTranslation"].split())
    require(run.params["projection.viewAngle"] == "x right y up z out", "Reef map must face north")
    # Reports are spaced far enough apart for at most one to be in flight.
    outage = run.config != "Reef"
    backup = run.config != "ReefIsolated"
    require(run.params["source.app[0].payload"] == "water=25.4 C"
            and (run.params["relayB.app[0].relay"] == "true") == backup, "Wrong reef scenario")
    for node, x, y, depth in [("source", 1800, 0, 5), ("relayA", 900, 250, 1),
                              ("relayB", 950, -250, 3), ("sink", 0, 0, 0.5)]:
        position = [float(run.params[f"{node}.mobility.initial{axis}"].removesuffix("m")) for axis in "XYZ"]
        require(position == [x, y, -depth] and run.params[node + ".app[0].depth"] == f"{depth}m",
                "Map and routing depth disagree for " + node)
        lon, lat = 151.9195 + x/102200, -23.44245 + y/110750
        pixel = (1080 * (lon-west)/(east-west), 88 + 720 * (north-lat)/(north-south))
        require(math.dist(pixel, (ox + x*sx, oy - y*sy)) < 0.5, "Wrong map position for " + node)
    routes = ["relayA"] * 2 + (["relayB" if backup else None] * 4 if outage else ["relayA"] * 4)
    script = json.loads(run.params["scenario.script"])
    require(('crash module="relayA"' in script) == outage
            and (not outage or 't="1170s"' in script), "Wrong outage")
    run.expect(**{"source.app[0].sourceSubmitted": 6, "sink.app[0].sinkUnique": 6-routes.count(None),
                  "sink.app[0].duplicate": 0, "relayB.app[0].cancelled": routes.count("relayA") if backup else 0})
    energy = {}
    for node in ("relayA", "relayB"):
        run.expect(**{node + ".app[0].relaySubmitted": routes.count(node)})
        energy[node] = round(run.counts[node + ".energyStorage.powerConsumption:timeavg"] * 3600, 4)
    events = []
    for i, relay in enumerate(routes):
        start = 1 + 600*i

        def samples(key):
            return [t for t, value in run.vectors[key] if start <= t < start+600 and value > 0]

        sent, = samples("source.app[0].submission")
        via = [n for n in ("relayA", "relayB") for _ in samples(n + ".app[0].submission")]
        arrivals = samples("sink.app[0].delivery")
        require(sent == start and via == ([relay] if relay else []) and len(arrivals) == len(via), "Wrong relay")
        heard = {n: samples(n + ".udp.packetReceived") for n in ("relayA", "relayB")}
        require(heard["relayB"] and bool(heard["relayA"]) == (not outage or i < 2), "Missing first hop")
        event = dict(sent=sent, via=relay, heard={n: ts[0] for n, ts in heard.items() if ts})
        if relay:
            forward, = samples(relay + ".app[0].submission")
            require(sent < heard[relay][0] < forward < arrivals[0] < sent+600, "Wrong relay timing")
            event.update(forward=forward, received=arrivals[0])
        events.append(event)
    return dict(events=events, joules=energy, crash=1170 if outage else None, backup=backup)


def axial(run):
    run.check_diagram("source", "gateway", "ship[0]", "ship[1]")
    wireless = run.config != "Cable"
    delivered = run.config != "Missed"
    route = ["sent", "ingress0", "egress0"] + (["ingress1"] if wireless else ["ingress2", "egress2"])
    route += ["ingress3", "bundle3"] + (["received"] if delivered else [])
    t = run.observation("source", route, 240)
    run.expect(**{"gateway.app[0].satSuccess": int(wireless), "sat[0].satApp.satReceipts": int(wireless),
                  "sat[0].satApp.groundHandoffs": int(wireless), "groundRelay.app[1].dtnAdmitted": 1,
                  "groundRelay.agent.accepted": 1, "groundRelay.agent.expired": 1,
                  "groundRelay.app[0].submitted": int(delivered), "shore.agent.delivered": int(delivered),
                  "shore.app[1].unique": int(delivered)})
    depth = dict(SITES["axial"]["series"])["2015-04-24T07:30:00Z"]
    require(run.params["source.app[0].payload"] == f"20150424T0730Z depth={depth}m"
            and run.params["source.mobility.initialZ"] == f"{depth}m", "Unmatched depth")
    contact = [float(s) for s in run.params["groundRelay.app[0].contacts"].split()[1:]]
    require(contact == ([110, 160] if delivered else [1, 2]), "Wrong contact")
    if delivered:
        require(t["bundle3"] < contact[0] < t["received"] < contact[1], "Wrong ground wait")
    bursts = run.bursts("source.wlan[0].radio", 120)
    uplink = run.bursts("ship[0].satRadio.transmitter", 110)
    if wireless:
        require(len(bursts) == 1 and bursts[0][0] == t["sent"] < bursts[0][1] < t["ingress0"]
                and len(uplink) == 2 and t["egress0"] < uplink[0][0] < uplink[1][1] < t["ingress1"],
                "Unexpected backup transmission")
    else:
        require(not bursts and not uplink, "Backup used while cable available")
    return dict(times=t, tx=bursts, uplink=uplink, contact=contact)


def gate(run):
    bounds = [float(run.params["chart." + key].removesuffix("deg"))
              for key in ("minLongitude", "minLatitude", "maxLongitude", "maxLatitude")]
    require(bounds == SITES["golden-gate"] and run.params["chart.epoch"] == "2023-06-15T03:38:00Z"
            and run.params["shore.mobility.initialLatitude"] == "37.807deg"
            and run.params["shore.mobility.initialLongitude"] == "-122.474deg", "Wrong AIS map or epoch")
    with (run.path / "positions.csv").open() as stream:
        header, *rows, end = csv.reader(stream)
    scale = 10 ** -int(header[3])
    require(header[:3] == ["RUN", "1", run.id] and end == ["COMPLETE", str(1800*scale)], "Bad AIS run")
    stations = {r[2].removeprefix("GoldenGate."): (r[1], r[3]) for r in rows if r[0] == "STATION"}
    for node in ("shore", "ship", "ferry", "second"):
        require(stations[node][1] == run.params[node + ".mmsi"]
                and run.params[node + ".utcEpochSeconds"] == "1686800280", "Wrong AIS station " + node)
    shore = stations["shore"][0]
    ships = {}
    for name, count in (("ship", 284), ("ferry", 629), ("second", 584)):
        track = [[int(r["time"]), float(r["latitude"]), float(r["longitude"])]
                 for r in csv.DictReader(run.params[name+".mobility.trackData"].splitlines())]
        fixes = []
        for r in rows:
            if r[0] == "DELIVERY" and r[2] == run.params[name+".mmsi"] and r[3] in ("1", "2", "3"):
                require(r[1] == shore and r[4] in ("161975000", "162025000"), "Invalid AIS delivery")
                fixes.append([round(int(r[7])/scale, 6), round(int(r[8])/600000, 7), round(int(r[9])/600000, 7)])
        require(track[0][0] == 0 and track[-1][0] == 1800 and len(fixes) == count,
                "Unexpected trace or fix count for " + name)
        ships[name] = dict(track=track, fixes=fixes)
    confirmed = run.config == "Confirmed"

    def event(node, message):
        prefix = r"^\[([\d.]+)\|GoldenGate\." + node + r"\.terApp\] "
        time, = re.findall(prefix + re.escape(message) + "$", run.log, re.M)
        return float(time)

    def tx(node, arrival):
        # Exclude bulletin transmissions. The only matching burst ends within
        # 100 microseconds before the recorded endpoint receives this frame.
        start, = [a for a, b in run.bursts(node + ".terRadio.transmitter", 1799)
                  if 0 < arrival-b < .0001]
        return start

    messages = []
    for sender, peer in [("ship", "shore"), ("shore", "ship")]:
        app = sender + ".terApp."
        run.expect(**{app+"requestsSubmitted": 1, app+"requestsSucceeded": 1})
        require((run.params[app+"acknowledgment"] == "true") == confirmed, "Unexpected ACK policy")
        text = run.params[app+"payload"]
        size = len(text.encode())
        sent = event(sender, f"Submitted VDE request 1 to {run.params[peer+'.mmsi']}, {size} bytes")
        received = event(peer, f"Received VDE short data from {run.params[sender+'.mmsi']}, {size} bytes")
        completed = event(sender, "VDE request 1 completed with result 0")
        start = tx(sender, received)
        ack = tx(peer, completed) if confirmed else None
        require(sent < start < received and (received < ack < completed if confirmed else start < completed < received),
                "Unexpected application and radio order")
        messages.append(dict(sender=sender, text=text, sent=sent, start=start,
                             received=received, ack=ack, completed=completed))
    return dict(ships=ships, messages=messages)


CASES = [
    (canyon, "Canyon", 1, 2300, "January JanuaryWindow September SeptemberWindow"),
    (gate, "GoldenGate", 1, 1800, "Confirmed Unconfirmed"),
    (reef, "Reef", 0, 3600, "Reef ReefOutage ReefIsolated"),
    (axial, "Axial", 0, 240, "Cable Backup Missed"),
]


def simulate(root):
    results = {}
    for read, network, seed, duration, configs in CASES:
        for config in configs.split():
            path = root / config
            path.mkdir()
            cmd = ["ardora", "--release", "-u", "Cmdenv", "-f", read.__name__+".ini",
                   "-c", config, "-r", "0", "--result-dir="+str(path)]
            with (path / "log").open("w") as log:
                result = subprocess.run(cmd, cwd=HERE, stdout=log, stderr=subprocess.STDOUT)
            if result.returncode:
                raise RuntimeError((path / "log").read_text()[-2500:])
            results[config] = read(Run(path, config, network, seed, duration))
            print(f"{config} passed", flush=True)
    require(results["Confirmed"]["ships"] == results["Unconfirmed"]["ships"], "AIS fixes changed with ACKs")
    precontact = {k: v for k, v in results["Backup"]["times"].items() if k != "received"}
    require(precontact == results["Missed"]["times"], "Changed pre-contact trace")
    return results


def embed(results, check):
    replay = HERE / "replay.html"
    old = replay.read_text()
    start, body = old.split("<!-- BEGIN FIELD DATA -->")
    _, end = body.split("<!-- END FIELD DATA -->")
    content = json.dumps(dict(sites=SITES, runs=results), separators=(",", ":"), allow_nan=False).replace("<", r"\u003c")
    block = [f'<script type="application/json" id="data">{content}</script>']
    for asset in sorted(DATA.iterdir()):
        if asset.suffix in (".jpg", ".png"):
            mime = "jpeg" if asset.suffix == ".jpg" else "png"
            image = base64.b64encode(asset.read_bytes()).decode()
            block.append(f'<img hidden alt="" id="{asset.name}" src="data:image/{mime};base64,{image}">')
    new = start + "<!-- BEGIN FIELD DATA -->\n" + "\n".join(block) + "\n<!-- END FIELD DATA -->" + end
    if check:
        require(new == old, "Archived inputs or results changed. Review before refreshing replay.html.")
    else:
        replay.write_text(new)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare against the saved replay without writing it")
    parser.add_argument("--results", type=Path, help="retain logs and raw measurements in a new directory")
    args = parser.parse_args()
    if args.results:
        args.results.mkdir(parents=True)
        runs = simulate(args.results.resolve())
    else:
        with TemporaryDirectory() as directory:
            runs = simulate(Path(directory))
    embed(runs, args.check)
