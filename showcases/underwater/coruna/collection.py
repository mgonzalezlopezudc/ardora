#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the two-station comparison, including the two isolated transmitters."""

import argparse
import csv
import hashlib
import math
import struct

from replay import DATA, HERE, bursts, embed, geography, position_at, require, run_scenario

NODES = {"E4CO": ("sensor", 42, 15), "EPCO": ("epco", 43, 3)}
DURATION = 900


def crossing(start, end, wall):
    """Fraction of the direct path at the breakwater centreline, if crossed."""
    (x, y), (a, b) = start, end
    (u, v), (c, d) = wall
    det = (a-x)*(d-v) - (b-y)*(c-u)
    if det:
        t = ((u-x)*(d-v) - (v-y)*(c-u)) / det
        s = ((u-x)*(b-y) - (v-y)*(a-x)) / det
        if 0 < t < 1 and 0 < s < 1:
            return t
    return None


def observations(rows, enabled, hold, vectors):
    # Times at the application and at the transmitter differ when the gate is closed.
    by_wire = {}
    totals = {}
    for site, (node, source, _) in NODES.items():
        with (DATA / (site.lower() + ".csv")).open() as stream:
            samples = list(csv.DictReader(stream)) if site in enabled else []
        tx = bursts(vectors[node + ".wlan[0].radio.transmissionState"], 2)
        totals[source] = len(samples)
        for i, (sample, (start, end)) in enumerate(zip(samples, tx, strict=True)):
            ns, value = int(sample["timeNs"]), float(sample["valueC"])
            wire = struct.pack(">BIQQHBBQd", 1, source, i, ns, 18, 1, 1, i, value).hex()
            require(start == ns / 1e9 + (hold if site == "EPCO" else 0) and abs(end - start - .932) < 1e-9,
                    f"Unexpected radio gate or duration at {site} sample {i}")
            by_wire[wire] = dict(site=site, seq=i, value=value, sample=ns / 1e9, tx=start, txEnd=end, events={})
    require([r["kind"] for r in rows[:2]] == ["source"] * 2 and
            {int(r["origin"]) for r in rows[:2]} == set(totals) and
            [r["kind"] for r in rows[-4:]] == ["sourceTotal", "sourceTotal", "sinkTotal", "finished"] and
            {int(r["origin"]): int(r["total"]) for r in rows[-4:-2]} == totals and
            float(rows[-1]["timeSeconds"]) == DURATION, "Incomplete observation recording")
    for row in rows[2:-4]:
        record = by_wire.get(row["recordHex"])
        kind = row["kind"]
        require(record is not None and kind not in record["events"], "Changed bytes or duplicate handoff")
        if kind == "sent":
            require(int(row["origin"]) == NODES[record["site"]][1], "Wrong source")
        record["events"][kind] = float(row["timeSeconds"])
    records = sorted(by_wire.values(), key=lambda r: (r["sample"], r["site"]))
    for r in records:
        require(r["events"].get("sent") == r["sample"], "Missing or late sample")
    require(int(rows[-2]["total"]) == sum("received" in r["events"] for r in records), "Wrong sink total")
    return records


def acoustic(records, scene, bathy, vectors, config):
    def local(point):
        return ((point[0] - scene["origin"][0]) * scene["east"], (scene["origin"][1] - point[1]) * scene["south"])

    wall = [local(p) for p in scene["wall"]]
    rx = vectors["modem.wlan[0].radio.receptionState"]
    attempts = dict(bursts(rx, 3))
    busy = dict(bursts(rx, 2))
    quality = dict(vectors["quality"])
    hits = 0
    for sample in sorted({r["sample"] for r in records}):
        pair = [r for r in records if r["sample"] == sample]
        for r in pair:
            sensor = local(scene["sites"][r["site"]])
            ship = position_at(scene["route"], r["tx"])
            z = NODES[r["site"]][2]
            distance = math.hypot(math.dist(sensor, ship), z - 2)
            r["range"] = round(distance, 1)
            t = crossing(sensor, ship, wall)
            if t is not None and config != "NoWall":
                hits += 1
                r.update(outcome="blocked", crossing=t)
            elif t is None:
                bathy.validate_segment((*sensor, z), (*ship, 2))
        # The receiver can lock on only one burst. With overlap its busy
        # tail ends at the end of the second signal, even on a failed decode.
        previous = None
        for r in sorted(pair, key=lambda a: a["tx"] + a["range"] / 1500):
            if "crossing" in r:
                continue
            if previous is not None and previous["end"] in busy:
                end = busy.pop(previous["end"])
                first = end - (r["txEnd"] - r["tx"])
                require(previous["first"] < first < previous["end"], "Unmatched interference interval")
                r["outcome"] = "busy"
            else:
                first = min(attempts)
                end = attempts.pop(first)
                snir = 10 * math.log10(quality.pop(end))
                r.update(snir=round(snir, 3), outcome="decoded" if snir > 3 else "threshold")
            require(abs((first - r["tx"]) * 1500 - r["range"]) < .2 and abs(end-first-.932) < 1e-9,
                    "Acoustic arrival disagrees with geometry or burst length")
            r.update(first=first, end=end)
            previous = r
    # INET may evaluate attenuation while checking a different reception.
    # A hit timestamp is not an arrival time for a blocked transmission.
    require([n for _, n in vectors["wallHits"]] == list(range(hits + 1)), "Wrong obstruction count")
    require(not (attempts or busy or quality), "Unmatched modem state or signal quality sample")


def forwarding(records, vectors, counts):
    delivered = []
    for r in records:
        e = r.pop("events")
        if r["outcome"] != "decoded":
            require(list(e) == ["sent"], "A lost observation was forwarded")
            continue
        require(list(e) == ["sent", "ingress0", "ingress1", "egress1", "ingress2", "egress3", "received"]
                and r["end"] == e["ingress0"] == e["ingress1"] <= e["egress1"] < e["ingress2"]
                == e["egress3"] < e["received"], "Wrong relay chain or order")
        r.update(submit=e["egress1"], station=e["ingress2"], sink=e["received"])
        delivered.append(r)

    delivered.sort(key=lambda r: r["end"])
    uplinks = bursts(vectors["ship.terRadio.transmitter.transmissionState"], 2)
    downlinks = bursts(vectors["station.terRadio.transmitter.transmissionState"], 2)
    ages = vectors["shore.app[0].observationDelay"]
    queue = []
    last_ack = 0
    for r, (start, finish), (confirmed, result), (receipt, age) in zip(
            delivered, uplinks, vectors["completion"], ages, strict=True):
        ack, = [a for a, b in downlinks if r["station"] < a and 0 < confirmed - b < .00001]
        require(result == 0 and r["submit"] == max(last_ack, r["end"]) < start < finish < r["station"] and
                r["station"] - finish < .00001 and receipt == r["sink"] < ack and
                abs(age - (receipt - r["sample"])) < 1e-9, "Wrong FIFO, VDE exchange or application age")
        queue.extend([(r["end"], 1), (r["submit"], 0)])
        r.update(uplink=start, ack=ack, confirmed=confirmed)
        last_ack = confirmed
    require(queue == vectors["waiting"], "Unmatched queue transition")
    n = len(delivered)
    for key in ["modem.app[0].transferred", "ship.terApp.accepted", "ship.terApp.submitted",
                "ship.terApp.completedSuccess", "station.terApp.handedOff", "bridge.app[0].submitted",
                "shore.app[0].received", "shore.app[0].unique"]:
        require(counts[key] == n, f"Wrong count at {key}")
    require(counts["ship.terApp.outstanding"] == counts["ship.terApp.queued"] == 0 and
            counts["shore.app[0].uniquePayloadBytes"] == n * 18, "Incomplete delivery")
    return n


def simulate(config, mode):
    params, counts, vectors, rows = run_scenario(config, mode, "CorunaCollection", DURATION, "collection.ini")
    bathy, scene = geography(params, DURATION)
    hold = 2 if config in ("Staggered", "NoWall") else 0
    for key, value in {
        "epco.mobility.initialLongitude": "-8.386deg", "epco.mobility.initialLatitude": "43.364deg",
        "epco.mobility.initialAltitude": "-3m", "epco.wlan[0].queue.gate.offset": "1s" if hold else "4s",
        "modem.wlan[0].radio.receiver.snirThreshold": "3dB", "modem.wlan[0].radio.receiver.snirThresholdMode": "min",
        "acousticMedium.obstacleLoss.typename": "inet.physicallayer.wireless.common.obstacleloss.IdealObstacleLoss",
    }.items():
        require(params[key] == value, f"Unexpected setting for {key}")
    wall = bathy.manifest["breakwater"]
    require(hashlib.sha256((DATA / "breakwater.xml").read_bytes()).hexdigest() == wall["sha256"] and
            ("Dique de Abrigo" in params["physicalEnvironment.config"]) == (config != "NoWall"),
            "Unexpected physical environment")
    scene.update(sites={"E4CO": scene["origin"], "EPCO": [-8.386, 43.364]}, wall=wall["centreline"])
    enabled = {"E4coOnly": ["E4CO"], "EpcoOnly": ["EPCO"]}.get(config, list(NODES))
    records = observations(rows, enabled, hold, vectors)
    acoustic(records, scene, bathy, vectors, config)
    delivered = forwarding(records, vectors, counts)
    print(f"{config} · {delivered}/{len(records)} unique at shore")
    return scene, records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    parser.add_argument("--check", action="store_true", help="compare the replay with five fresh runs")
    args = parser.parse_args()
    runs = {}
    for config in ("Together", "Staggered", "NoWall", "E4coOnly", "EpcoOnly"):
        current, runs[config] = simulate(config, args.mode)
        if config == "Together":
            scene = current
        require(scene == current, "Different routes or sites")
    solo = {r["sample"]: {} for r in runs["E4coOnly"]}
    for config in ("E4coOnly", "EpcoOnly"):
        for r in runs.pop(config):
            solo[r["sample"]][r["site"]] = r
    for a, b, c in zip(*runs.values(), strict=True):
        single = solo[a["sample"]][a["site"]]
        for key in ("site", "seq", "sample", "value"):
            require(a[key] == b[key] == c[key] == single[key], "Offered measurements changed")
        require(c["outcome"] == "decoded" and b["tx"] == c["tx"], "Invalid no-wall control")
        if a["outcome"] == "blocked":
            require(single["outcome"] == b["outcome"] == "blocked", "Inconsistent barrier")
        else:
            require(single["outcome"] == b["outcome"] == "decoded" and
                    abs(single["first"] - a["first"]) < 1e-9 and abs(single["end"] - a["end"]) < 1e-9,
                    "Simultaneous arrivals differ from isolated links")
            a["soloSnir"] = single["snir"]
    scene["runs"] = runs
    embed(HERE / "collection.html", scene, args.check)


if __name__ == "__main__":
    main()
