#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run the port, coastal profiles and single-hop convergence layers in matched controls."""
import argparse
import csv
from functools import reduce
from operator import xor
from pathlib import Path
import subprocess
import tempfile

from maritime import ROOT, require


def simulate(folder, mode, scenario, name, ini, horizon, *options):
    target = folder / name
    target.mkdir()
    command = [str(ROOT / "bin/ardora"), "--" + mode, "-u", "Cmdenv", "-f", ini,
               "-c", name, "-r", "0", f"--result-dir={target}", *options]
    with (target / "run.log").open("w") as stream:
        status = subprocess.run(command, cwd=ROOT / "showcases" / scenario, stdout=stream, stderr=subprocess.STDOUT)
    log = (target / "run.log").read_text()
    require(not status.returncode and f"Simulation time limit reached -- at t={horizon}s" in log and
            "configuration entries had no effect" not in log, str(target / "run.log"))
    sca, = target.glob("*.sca")
    lines = sca.read_text().splitlines()
    require(f"attr configname {name}" in lines and "attr runnumber 0" in lines, f"Unexpected run in {sca}")
    data = {}
    for line in lines:
        if line.startswith("scalar "):
            _, path, key, value = line.split(maxsplit=3)
            if path.endswith((".aisApp", ".terApp", ".aisMac", ".reporting", ".ltp", ".endpoint")):
                data[path.split(".", 1)[1] + "." + key] = float(value)
    return data


def expected(data, prefix, **values):
    for key, value in values.items():
        name = prefix + "." + key
        require(data.get(name) == value, f"{name} expected {value}, got {data.get(name)}")


def received_bits(path):
    # Independent decoder for the single-sentence messages selected below.
    for sentence in path.read_text().splitlines():
        body, checksum = sentence[1:].split("*")
        require(reduce(xor, body.encode()) == int(checksum, 16), "Bad NMEA checksum")
        kind, count, _, _, _, payload, fill = body.split(",")
        require(kind == "AIVDM" and count == "1", "Unexpected NMEA framing")
        bits = "".join(f"{ord(c) - (56 if c >= chr(96) else 48):06b}" for c in payload)
        yield bits[:len(bits) - int(fill)]


def check_radio(directory):
    frames = list(received_bits(directory / "received.nmea"))
    met = [b for b in frames if b[:6] == "001000"]
    marks = [b for b in frames if b[:6] == "010101"]
    require(len(met) == 4 and len(marks) == 5, "Incorrect number of received AIS messages")
    for frame, minute, wind, level in zip(met, [1, 2, 3, 1], [14, 15, 18, 14], [1000, 4001, 965, 1000]):
        # Direct field-by-field construction from the IMO Circ.289 FI 31 table.
        fields = [(6, 8), (2, 0), (30, 2240001), (2, 0), (10, 1), (6, 31),
                  (25, 2**25 - 503100), (24, 2602140), (1, 0), (5, 14), (5, 8), (6, minute),
                  (7, wind), (7, 127), (9, 360), (9, 360), (11, 1024), (7, 101), (10, 501),
                  (9, 511), (2, 3), (8, 127), (12, level), (2, 3), (8, 255), (9, 360)]
        fields += [(8, 255), (9, 360), (5, 31)] * 2 + [(8, 255), (6, 63), (9, 360)] * 2
        fields += [(4, 13), (10, 501), (3, 7), (9, 510), (2, 3), (10, 0)]
        require(len(frame) == 360 and frame == "".join(f"{v:0{w}b}" for w, v in fields), "FI 31 mismatch")
    for index, frame in enumerate(marks):
        virtual = int(index == 3)
        name = "TEMPORARY" if virtual else "ENTRANCE"
        name_bits = "".join(f"{ord(c) & 63:06b}" for c in name.ljust(20, "@"))
        # Annex 7 Table 71. A small physical mark uses four one-metre
        # dimensions. The virtual mark has no physical extent.
        dimension = 1 - virtual
        latitude = 26022000 if index in (1, 2) else 26021400
        fields = [(6, 21), (2, 0), (30, 992240011 + virtual), (5, 24), (120, int(name_bits, 2)),
                  (1, 0), (28, 2**28 - 5031000), (27, latitude), (9, dimension), (9, dimension),
                  (6, dimension), (6, dimension), (4, 0), (6, [59, 60, 59, 35, 25][index]),
                  (1, int(index in (1, 2))), (9, 0), (1, virtual), (2, 0)]
        require(len(frame) == 272 and frame == "".join(f"{v:0{w}b}" for w, v in fields),
                f"Message 21 mismatch for mark {index}")
    levels = [line.split("  level ")[-1] for line in (directory / "run.log").read_text().splitlines()
              if "FI31 received" in line]
    require(levels == ["0 cm", "unknown", "-35 cm"], f"Wrong received weather sequence {levels}")
    with (directory / "shore.csv").open() as stream:
        rows = list(csv.reader(stream))
    scale = 10 ** int(rows[0][3])
    transmissions = {(r[2], r[4], r[5]): int(r[6]) - int(r[5]) for r in rows if r[0] == "TX"}
    lengths = [transmissions[r[1], r[4], r[5]] * scale for r in rows
               if r[0] == "ADMISSION" and r[3] in ("8", "21")]
    require(len(lengths) == 9 and all(1 < t * 2250 / 60 <= 2 for t in lengths), "Expected two-slot bursts")


def harbour(folder, mode):
    for name in ("Arrival", "HarbourReports", "ConnectedPort", "MissedCancellation", "Hydrography",
                 "FixedBeacon", "OldWeather", "AgeBoundary", "PreviousFebruary"):
        data = simulate(folder, mode, "vdes/coruna", name, "harbour.ini", 1560)
        require(data["shore.reporting.reportsReceived:count"] == data["ship.aisMac.reportsTransmitted:count"] == 199,
                f"{name} ship position traffic changed")
        if name in ("Arrival", "HarbourReports", "Hydrography"):
            for node in ("ship", "shore"):
                expected(data, node + ".terApp", requestsSucceeded=1)
        if name == "FixedBeacon":
            expected(data, "ship.aisApp", aidReports=1, offPosition=0, suspectedGnssAnomalies=1)
        elif name == "PreviousFebruary":
            expected(data, "ship.aisApp", weatherAccepted=1, weatherStale=0, lastWaterLevelCm=15)
            require("FI31 received sampleUtc=1675213200 " in (folder / name / "run.log").read_text(),
                    "Expected the original February sample time")
        elif name == "AgeBoundary":
            expected(data, "ship.aisApp", weatherAccepted=0, weatherStale=4)
        elif name == "OldWeather":
            expected(data, "ship.aisApp", weatherAccepted=0, weatherStale=3, aidReports=3)
            require("ship.aisApp.lastWaterLevelCm" not in data, "An old water level reached the display")
        elif name == "Hydrography":
            expected(data, "ship.aisApp", weatherAccepted=3, lastWaterLevelCm=25, aidReports=3, offPosition=1)
        elif name in ("HarbourReports", "ConnectedPort", "MissedCancellation"):
            check_radio(folder / name)
            expected(data, "ship.aisApp", weatherAccepted=3, weatherStale=1, lastWaterLevelCm=-35,
                     aidReports=5, unusableTimestamp=1, offPosition=1, virtualAids=1, safetyReports=1)
            expected(data, "shore.aisApp", sent=10, failed=0, weatherSuppressed=2)
        if name in ("ConnectedPort", "MissedCancellation"):
            missing = int(name == "MissedCancellation")
            expected(data, "ship.terApp", warningsAccepted=1, cancellationsAccepted=1 - missing, warningsActive=missing)
            issue = data["ship.terApp.lastIssueSeconds"]
            end = data.get("ship.terApp.lastCancellationSeconds", 1560)
            require(245 < issue < 400 and (end == 1560 if missing else 405 < end < 480), "Warning interval")
            # Authority's exercise publications are at 08:04:00 and 08:06:40.
            print(f"{name} at 480 s: {missing} stale warnings, {issue - 240:.3f} s without the warning, "
                  f"{min(480, end) - 400:.3f} s stale")
        print(name, "passed")


def transfer(folder, mode):
    # The report cancels a timeout that would otherwise span the entire gap.
    future = folder / "future-gap"
    future.mkdir()
    data = simulate(future, mode, "maritimeltp", "Clear", "omnetpp.ini", 15,
                    "--**.ltp.gapStart=2.5s", "--**.ltp.gapEnd=8s")
    expected(data, "sensor.app[0].ltp", ltpConfirmed=1, ltpAttempts=1, ltpSuspendedSeconds=0)
    require(2 < data["sensor.app[0].ltp.ltpConfirmedAt"] < 2.5, "Report did not precede the gap")

    for name in ("Clear", "Gap", "ReportLoss", "AckLoss", "Expired", "Udp", "Tcp", "TcpGap", "UdpGap", "UnannouncedGap",
                 "ClosedStart", "InFlight", "ExpireInGap"):
        data = simulate(folder, mode, "maritimeltp", name, "omnetpp.ini", 15)
        delivery = data.get("sink.app[0].endpoint.deliveredAtNs")
        if name in ("ClosedStart", "ExpireInGap"):
            live = int(name == "ClosedStart")
            expected(data, "sensor.app[0].ltp", ltpConfirmed=live, ltpAttempts=live, ltpSuspendedSeconds=0)
            require(delivery == (8100888000 if live else None), "Unexpected transmission during the outage")
        elif name == "InFlight":
            expected(data, "sensor.app[0].ltp", ltpConfirmed=1, ltpAttempts=1, ltpSuspendedSeconds=0,
                     ltpSocketErrors=1)
            expected(data, "sink.app[0].ltp", ltpConfirmed=0, ltpDeferred=1, ltpAttempts=1)
            require(2.15 < data["sensor.app[0].ltp.ltpConfirmedAt"] < 2.3, "Report was already in flight")
        elif name == "TcpGap":
            require(8e9 < delivery < 15e9, "TCPCL failed to resume")
        elif name in ("Udp", "Tcp", "UdpGap"):
            require(2e9 < delivery < 3e9, f"{name} delivery outside contact")
        elif name == "UnannouncedGap":
            expected(data, "sensor.app[0].ltp", ltpConfirmed=0, ltpAttempts=3, ltpDuplicateBlockBytes=118)
            expected(data, "sink.app[0].ltp", ltpConfirmed=0, ltpAttempts=3)
            require(delivery == 2100888000, "In-flight data was lost in the outage")
        else:
            live = int(name != "Expired")
            expected(data, "sensor.app[0].ltp", ltpConfirmed=live, ltpAttempts=live + (name == "ReportLoss"),
                     ltpDuplicateBlockBytes=59 if name == "ReportLoss" else 0, ltpIgnored=0,
                     ltpSuspendedSeconds=5.95 if name == "Gap" else 0)
            expected(data, "sink.app[0].ltp", ltpConfirmed=live, ltpAttempts=live + (name in ("ReportLoss", "AckLoss")),
                     ltpDeferred=int(name == "Gap"), ltpIgnored=0)
            require(delivery == (2100888000 if live else None), f"{name} unexpected BPv7 delivery time")
            if name == "ReportLoss":
                expected(data, "sink.app[0].ltp", ltpRepeatedCheckpoints=1)
                require(3.1 < data["sensor.app[0].ltp.ltpConfirmedAt"] < 3.3,
                        "A matching duplicate must trigger the report before the 5 s RS timeout")
            if live:
                confirmation = data["sensor.app[0].ltp.ltpConfirmedAt"]
                require((8 < confirmation < 9) if name == "Gap" else (2 < confirmation < 4), "Wrong feedback window")
        print(name, "delivery ns", delivery)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), default="release")
    args = parser.parse_args()
    folder = Path(tempfile.mkdtemp(prefix="ardora-harbour-"))
    print("Results in", folder, flush=True)
    harbour(folder, args.mode)
    transfer(folder, args.mode)
    for name in ("TwoRay", "CurvedEarth", "OpenWater", "Headland"):
        data = simulate(folder, args.mode, "maritimecoast", name, "omnetpp.ini", 180)
        count = data["shore.reporting.reportsReceived:count"]
        require(count == (0 if name == "Headland" else 12), f"Unexpected reception count in {name}")
        print(name, "shore receptions", int(count))


if __name__ == "__main__":
    main()
