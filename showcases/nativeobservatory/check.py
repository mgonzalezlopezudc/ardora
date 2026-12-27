#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the native collection window or check a saved trace and replay table."""
import argparse
import csv
import math
from pathlib import Path
import struct
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
CASES = ("Small", "NoRoute", "Alias", "MissingAnchor", "DeafGateway", "Peer", "Malformed", "Fleet")
FIELDS = ("site", "vehicle", "gateway", "offered_s", "collected_s", "offloaded_s",
          "delivered_s", "fix_error_m", "wire_hex")
WIRE = struct.Struct(">BBBBIIIQiII")
SECOND = 10**9
OFFER = 60 * SECOND
# INET rounds the PHY header and UWAN body to ticks separately.
FRAME = round(96 * SECOND / 52800) + round((43 + 2320 + 4) * 8 * SECOND / 52800)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def record(site, case):
    # The independent peer uses a negative temperature and distinctive counters.
    if site == 1 and case in ("Peer", "Malformed"):
        return (3 if case == "Malformed" else 2, 1, 1, 1, 1, 9, 257, OFFER, -7512, 3, 5)
    return (2, 1, 1, 1, site, 1, 1, OFFER, 15000, 1, 1)


def seconds(ns):
    return f"{ns / SECOND:.9f}"


def flight(east, south, depth):
    return round(math.dist((east, south, depth), (1, -3, 7)) * SECOND / 1500)


def timing(vehicle, index, side):
    offset = 50_000_000 + 25_000_000 * (vehicle - 1)
    centre = (side - 1) * 2.5
    delay = flight(5 * (index % side) - centre, 5 * (index // side) - centre, 10)
    phase = offset + 450_000_000 * (index + 2)
    return phase, phase + FRAME + delay, 90 * SECOND + offset + FRAME + flight(0, -30, 5)


def check_rows(rows):
    """Check a complete fleet inventory. Empty timestamps denote lost stages."""
    require(len(rows) == 512, "expected exactly 512 site rows")
    for site, row in enumerate(rows, 1):
        index, sector = divmod(site - 1, 8)
        vehicle = sector + 1
        require(tuple(row) == FIELDS and all(isinstance(s, str) for s in row.values()), "invalid row")
        require((row["site"], row["vehicle"], row["gateway"]) ==
                (str(site), str(vehicle), str(sector // 4 + 1)), f"misassigned site {site}")
        wire = bytes.fromhex(row["wire_hex"])
        require(len(wire) == WIRE.size and wire.hex() == row["wire_hex"] and WIRE.unpack(wire) ==
                record(site, "Fleet"), f"invalid wire record for {site}")
        require(row["offered_s"] == seconds(OFFER), f"invalid offer time for {site}")
        _, arrival, offload = timing(vehicle, index, 8)
        c, o, d = (row[k] for k in FIELDS[4:7])
        error = row["fix_error_m"]
        require(not error or 0 <= float(error) <= 1e-5, f"invalid fix for {site}")
        require(not c or c == seconds(OFFER + arrival), f"invalid collection for {site}")
        require(not o or (c and error and o == seconds(offload)), f"invalid offload for {site}")
        require(not d or (o and d == seconds(offload + 40_000_000 + (2 + 36 * 64) * 8000)),
                f"invalid delivery for {site}")


def read_sites(path):
    """Return one validated dictionary per site, sorted by one-based identity."""
    with Path(path).open(newline="") as stream:
        reader = csv.DictReader(stream, strict=True)
        require(tuple(reader.fieldnames or ()) == FIELDS, "invalid replay header")
        rows = list(reader)
    check_rows(rows)
    return rows


def decode(case, trace):
    vehicles, side = (8, 8) if case == "Fleet" else (1, 2)
    events, fixes, ranges = {}, {}, set()
    if case == "Alias":
        # A transmitted route advertisement and an address collision
        # distinguish this failure from withholding the route in NoRoute.
        evidence = [line for line in trace.splitlines() if not line.startswith("CONTACT ")]
        require(evidence == [f"UWAN tx 50000000 02-00-00-00-00-10 0 {FRAME}",
                             f"UWAN tx 2300000000 02-00-00-00-00-10 0 {FRAME}",
                             "OCEAN tx 513 1 30050000000 37"] +
                [f"OCEAN rejected {site} 1 60" for site in range(1, 5)], "alias path differs")
        trace = "\n".join(line for line in trace.splitlines() if line.startswith("CONTACT "))
    for line in trace.splitlines():
        tag, kind, node, *data = line.split()
        require(tag == "CONTACT", line)
        node = int(node)
        if kind in ("fix", "hold"):
            require(1 <= node <= vehicles and node not in fixes, line)
            if case == "MissingAnchor":
                require(kind == "hold" and data == ["2"], line)
                fixes[node] = ""
            else:
                require(kind == "fix", line)
                error = math.dist(tuple(map(float, data)), (3, 1, 7))
                require(error <= 1e-5, line)
                fixes[node] = f"{error:.12g}"
        elif kind == "range":
            source, sent, received = map(int, data)
            index, sector = divmod(source - 1, vehicles)
            require(node == sector + 1 and source not in ranges, line)
            phase, arrival, _ = timing(node, index, side)
            require((sent, received) == (30 * SECOND + phase, 30 * SECOND + arrival), line)
            ranges.add(source)
        else:
            stamp, wire = data
            values = WIRE.unpack(bytes.fromhex(wire))
            site = values[4]
            require(values == record(site, case) and (site, kind) not in events, line)
            events[site, kind] = (node, int(stamp), wire)

    anchors = {side - 1, side * (side - 1)}
    if case != "MissingAnchor":
        anchors.add(0)
    require(ranges == {i * vehicles + v for i in anchors for v in range(1, vehicles + 1)}, "missing anchor")
    require(len(fixes) == vehicles, "missing navigation decision")
    rows = []
    for site in range(1, vehicles * side**2 + 1):
        index, sector = divmod(site - 1, vehicles)
        vehicle, gateway = sector + 1, sector // 4 + 1
        _, arrival, offload = timing(vehicle, index, side)
        wire = WIRE.pack(*record(site, case)).hex()

        def expect(stage, node, time):
            got = events.pop((site, stage), None)
            require(got == (node, time, wire), f"{case} {stage} {site} mismatch {got}")
            return seconds(got[1])

        offered = expect("offer", site, OFFER)
        collected = offloaded = delivered = ""
        if case == "Malformed" and site == 1:
            expect("reject", vehicle, OFFER + arrival)
        elif case not in ("NoRoute", "Alias"):
            collected = expect("collect", vehicle, OFFER + arrival)
            if case not in ("MissingAnchor", "DeafGateway"):
                offloaded = expect("offload", gateway, offload)
                count = side**2 - int(case == "Malformed")
                delivered = expect("deliver", 0, offload + 40_000_000 + (2 + 36 * count) * 8000)
        values = (site, vehicle, gateway, offered, collected, offloaded, delivered, fixes[vehicle], wire)
        rows.append(dict(zip(FIELDS, map(str, values))))
    require(not events, f"{case} unexpected packets {list(events)[:5]}")
    return rows


def run(case, out, mode):
    with tempfile.TemporaryDirectory() as work:
        args = ["ardora", "--" + mode, "-u", "Cmdenv", "-r", "0", "-c",
                "Small" if case in ("Peer", "Malformed") else case, "--result-dir=" + work]
        if case in ("Peer", "Malformed"):
            wire = WIRE.pack(*record(1, case)).hex()
            args.append(f'--**.peer[2].contact.peerBytes="{wire}"')
        process = subprocess.run(args, cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    log = process.stdout
    require(not process.returncode and "Simulation time limit reached -- at t=91s" in log
            and "Calling finish() at end of Run #0" in log, log[-2000:])
    prefixes = ("CONTACT ",)
    if case == "Alias":
        prefixes += ("UWAN tx 50000000 ", "UWAN tx 2300000000 ", "OCEAN tx 513 1 ", "OCEAN rejected ")
    trace = "".join(line for line in log.splitlines(True) if line.startswith(prefixes))
    rows = decode(case, trace)
    (out / f"{case}.log").write_text(trace)
    if case == "Fleet":
        with (out / "sites.csv").open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=FIELDS, lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    print(case, sum(bool(row["delivered_s"]) for row in rows), "of", len(rows), "delivered", flush=True)


def verify(out):
    for case in CASES:
        rows = decode(case, (out / f"{case}.log").read_text())
        if case == "Fleet":
            require(read_sites(out / "sites.csv") == rows, "replay differs from native outcomes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument("--output", type=Path)
    target.add_argument("--verify", type=Path)
    args = parser.parse_args()
    if args.output:
        args.output.mkdir(parents=True, exist_ok=False)
        for case in CASES:
            run(case, args.output, args.mode)
    verify(args.output or args.verify)
