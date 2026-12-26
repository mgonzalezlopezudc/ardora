#!/usr/bin/env python3
"""Exercise the S-124, route upload and simulated Ethernet profiles."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
import math
from pathlib import Path
import struct
import subprocess
import tempfile
from xml.etree import ElementTree

HERE = Path(__file__).resolve().parent
LAUNCHER = HERE.parents[1] / "bin/ardora"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def run(directory, mode, config, limit, *options, error=None):
    scenario = config.split("-")[0]
    target = directory / config
    target.mkdir()
    with (target / "run.log").open("w") as log:
        proc = subprocess.run([LAUNCHER, "--" + mode, "-u", "Cmdenv", "-f", HERE / "omnetpp.ini", "-c", scenario, "-r", "0",
                               f"--result-dir={target}", *options], cwd=target, stdout=log, stderr=subprocess.STDOUT)
    output = (target / "run.log").read_text()
    if error:
        require(proc.returncode != 0 and error in output, f"{config} expected {error}")
        return
    require(proc.returncode == 0 and f"Simulation time limit reached -- at t={limit}s" in output
            and "Calling finish()" in output, f"{config} did not finish normally")
    scalar_file, = target.glob("*.sca")
    lines = scalar_file.read_text().splitlines()
    for attr in [f"configname {scenario}", "runnumber 0", "seedset 0"]:
        require(f"attr {attr}" in lines, f"{config} missing {attr}")
    result = {}
    for line in lines:
        if line.startswith("scalar "):
            parts = line.split()
            if len(parts) == 4:
                _, node, name, value = parts
                result[node.split(".", 1)[1], name] = float(value)
    return result


def compare(result, module, **values):
    for name, value in values.items():
        actual = result[module, name]
        require(math.isclose(actual, value, rel_tol=0, abs_tol=1e-8), f"{module} {name} expected {value}, got {actual}")


def warnings(directory, mode):
    # Status at the receiving ship. Publication time belongs to the evaluator.
    ship = "ship.terApp"
    issue = (HERE / "issue.gml").stat().st_size
    cancel = (HERE / "cancel.gml").stat().st_size
    for config, first, withdrawn, active, ignored, outside, query, west, east in [
        ("Earlier", 1, 1, 0, 0, 0, 0, 2, 0),
        ("Passage", 1, 0, 1, 0, 0, 0, 1, 0),
        ("Recovery", 1, 1, 0, 0, 0, 1, 1, 1),
        ("Replay", 1, 1, 0, 2, 0, 1, 1, 3),
        ("Outside", 0, 0, 0, 0, 4, 1, 1, 3),
        ("CancellationFirst", 0, 1, 0, 1, 0, 0, 0, 2),
    ]:
        result = run(directory, mode, config, 720)
        compare(result, ship, warningsAccepted=first, cancellationsAccepted=withdrawn, warningsActive=active,
                ignoredDatasets=ignored, outsideArea=outside, datasetsReceived=first + withdrawn + ignored + outside,
                queryCount=query, requestsSucceeded=query)
        compare(result, "shore[0].terApp", requestsSucceeded=west, datasetBytesSubmitted=issue + cancel if west else 0)
        compare(result, "shore[1].terApp", requestsSucceeded=east,
                datasetBytesSubmitted=cancel * (east - 1) + issue if east >= 2 else cancel * east)
        if first:
            compare(result, ship, lastProvider=2240002 if query else 2240001)
            start = result[ship, "lastIssueSeconds"]
            end = result[ship, "lastCancellationSeconds"] if withdrawn else 720
            require(120 < start < 130 and (470 < end < 490 if query else 385 < end <= 720), config)
            compare(result, ship, secondsWithWarning=end - start)
            print(f"{config} missed issue for {start - 120:.3f} s, stale for {end - 280:.3f} s")
        else:
            compare(result, ship, secondsWithWarning=0)

    # Two distinct issuers publish warning 1/2026 under the same series.
    # The eastern relay later repeats both original datasets.
    result = run(directory, mode, "TwoAgencies", 720)
    compare(result, "shore[0].terApp", requestsSucceeded=3)
    compare(result, "shore[1].terApp", requestsSucceeded=2)
    compare(result, ship, warningsAccepted=2, cancellationsAccepted=1, warningsActive=1,
            ignoredDatasets=2, datasetsReceived=5, **{"activeWarnings:max": 2, "activeWarnings:last": 1})
    log = (directory / "TwoAgencies" / "run.log").read_text()
    identities = [line.split("Active S-124 ")[1] for line in log.splitlines() if "Active S-124 " in line]
    require(identities == ["agency=HARBOUR series=EXERCISE type=1 year=2026 number=1"], identities)


def handover(directory, mode):
    # Move the ship through the same overlap ten frames earlier. Neither
    # shore station changes its schedule, and the query must follow the ship.
    samples = [(0, -600), (200, -600), (280, 0), (336, 0), (396, 570), (720, 570)]
    track = "".join(f"<sample time='{t}' x='{x}' y='0' z='0'/>" for t, x in samples)
    shifted = f'--*.ship.mobility.trajectory=xml("<trajectory>{track}</trajectory>")'
    ship = "ship.terApp"
    cancel = (HERE / "cancel.gml").stat().st_size
    # Run 0 times apply to these trajectories, allocations and seed only.
    for config, options, query_at, cleared, provider, west, east in [
        ("AutoRecovery", [], 388.8, 397.86583480275, 2240002, 1, 1),
        ("AutoRecovery-shifted", [shifted], 364.8, 373.86583480275, 2240002, 1, 1),
        ("AutoNoFile", [], 388.8, None, 2240001, 1, 0),
        ("AutoEarlier", [], None, 388.212503561708, 2240001, 2, 0),
    ]:
        result = run(directory, mode, config, 720, "--cmdenv-log-prefix=%t %M ", *options)
        queries = int(query_at is not None)
        withdrawn = int(cleared is not None)
        compare(result, ship, queryCount=queries, requestsSubmitted=queries, requestsSucceeded=queries,
                warningsAccepted=1, warningsActive=1 - withdrawn, cancellationsAccepted=withdrawn,
                datasetsReceived=1 + withdrawn, lastProvider=provider, lastIssueSeconds=123.892500667128,
                secondsWithWarning=(cleared or 720) - 123.892500667128)
        compare(result, "shore[0].terApp", requestsSubmitted=2, requestsSucceeded=west)
        compare(result, "shore[1].terApp", requestsSubmitted=east, requestsSucceeded=east, datasetBytesSubmitted=cancel * east)
        if cleared is not None:
            compare(result, ship, lastCancellationSeconds=cleared)
        log = (directory / config / "run.log").read_text().splitlines()
        actions = [line for line in log if "S-124 handover query" in line]
        # A successful short-data acknowledgement is possible even without a file.
        confirmations = [float(line.split()[0]) for line in log
                         if "WarningPassage.ship.terApp VDE service request 1 completed with 0" in line]
        require(len(actions) == len(confirmations) == queries, f"{config} unexpected query count")
        if query_at is not None:
            require(actions[0] == f"{query_at} WarningPassage.ship.terApp S-124 handover query to 2240002 at {query_at}",
                    f"{config} unexpected query destination or time: {actions}")
            require(abs(confirmations[0] - query_at - 6.745834876267) < 1e-8,
                    f"{config} unexpected query confirmation: {confirmations}")
        print(f"{config} queries {queries}, eastern replies {east}, stale for {(cleared or 720) - 280:.3f} s")


def congestion(directory, mode):
    ship = "ship.terApp"
    east = "shore[1].terApp"
    size = 3 * (HERE / "issue.gml").stat().st_size + (HERE / "cancel.gml").stat().st_size
    # Request 4 is the requested cancellation. Verify which submissions
    # succeeded even when both policies have the same completion count.
    for config, order, expired, cleared in [
        ("Congested", [1, 2, 3, 4], [], 421.865834100530),
        ("Priority", [1, 4, 2, 3], [], 402.665834650644),
        ("CongestedDeadline", [1, 2], [3, 4], None),
        ("PriorityDeadline", [1, 4], [2, 3], 402.665834650644),
        ("Congested-wide", [1, 2, 3, 4], [], 407.492501164361),
        ("Priority-wide", [1, 4, 2, 3], [], 397.892501468572),
    ]:
        options = ["--*.shore[1].terMac.uplinkLanes=5"] if config.endswith("-wide") else []
        result = run(directory, mode, config, 720, "--cmdenv-log-prefix=%t %M ", *options)
        compare(result, "shore[0].terApp", requestsSubmitted=2, requestsSucceeded=1)
        compare(result, east, requestsSubmitted=4, requestsSucceeded=len(order), datasetBytesSubmitted=size)
        withdrawn = int(cleared is not None)
        compare(result, ship, queryCount=1, requestsSucceeded=1, warningsAccepted=1,
                datasetsReceived=1 + len(order), ignoredDatasets=len(order) - withdrawn,
                warningsActive=1 - withdrawn, cancellationsAccepted=withdrawn,
                lastProvider=2240002 if withdrawn else 2240001,
                secondsWithWarning=(cleared or 720) - 123.892500667128)
        if cleared is None:
            require((ship, "lastCancellationSeconds") not in result, f"{config} unexpected cancellation")
        else:
            compare(result, ship, lastCancellationSeconds=cleared)
        log = (directory / config / "run.log").read_text().splitlines()
        outcomes = [line.split() for line in log if "WarningPassage.shore[1].terApp VDE service request " in line]
        expected = [(i, 0) for i in order] + [(i, 3) for i in expired]
        require([(int(row[5]), int(row[-1])) for row in outcomes] == expected, f"{config} outcomes {outcomes}")
        print(f"{config} confirmed {order}, expired {expired}, stale for {(cleared or 720) - 280:.3f} s")


def routes(directory, mode):
    for config, receipts in [("Routes", 2), ("NoReceipt", 0)]:
        result = run(directory, mode, config, 190)
        compare(result, "shore[0].terApp", uploadsDelivered=2, uploadsOpened=receipts)
        compare(result, "ship.terApp", routesInstalled=1, staleRoutes=1, malformedUploads=0, routeEdition=2,
                waypoints=2, originLatitude=43.37, originLongitude=-8.37,
                destinationLatitude=43.363, destinationLongitude=-8.394)
        print(f"{config} opened receipts {receipts}, destination from edition 2")

    # Upload 51 arrives intact but its second waypoint cannot be resolved.
    # Only the following valid upload 52 warrants an application receipt.
    bad = directory / "bad.xml"
    bad.write_text((HERE / "route1.xml").read_text().replace('href="#end"', 'href="#missing"'))
    override = f"""--*.shore[0].terApp.uploads=xml("<uploads><upload at='60s' file='{bad}'/><upload at='120s' file='{HERE / "route2.xml"}'/></uploads>")"""
    result = run(directory, mode, "Routes-recovery", 190, override)
    compare(result, "shore[0].terApp", uploadsDelivered=2, uploadsOpened=1, lastOpenedUploadId=52)
    compare(result, "ship.terApp", routesInstalled=1, staleRoutes=0, malformedUploads=1, routeEdition=2,
            waypoints=2, originLatitude=43.37, originLongitude=-8.37,
            destinationLatitude=43.363, destinationLongitude=-8.394)
    require("Unresolved route reference" in (directory / "Routes-recovery/run.log").read_text(),
            "Invalid route did not reach reference resolution")


def raw_bridge(directory, mode, scenario, payload, expected):
    # LINKTYPE_USER0 holds application bytes. INET's file producer injects
    # one datagram at 1 s without the ARDORA sender's creation time tag.
    capture = directory / (scenario + ".pcap")
    with capture.open("wb") as file:
        file.write(struct.pack("<IHHIIII", 0xa1b2c3d4, 2, 4, 0, 0, 65535, 147))
        # INET 4.8 reads ahead and emits a null packetCreated at EOF,
        # which violates its signal type in debug. Keep the next record
        # beyond the 5 s horizon. Both consoles must receive exactly one.
        for second in (1, 6):
            file.write(struct.pack("<IIII", second, 0, len(payload), len(payload)))
            file.write(payload)
    config = directory / (scenario + ".ini")
    config.write_text(f"""[Config {scenario}]
extends = BridgeLan
sim-time-limit = 5s
*.adapter.app[0].typename = "UdpSourceApp"
*.adapter.app[0].source.typename = "PcapFilePacketProducer"
*.adapter.app[0].source.packetNameFormat = "Bridge"
*.adapter.app[0].source.packetLength = 0B
*.adapter.app[0].source.filename = "{capture}"
*.adapter.app[0].io.destAddress = "239.192.0.2"
*.adapter.app[0].io.destPort = 60002
""")
    result = run(directory, mode, scenario, 5, "-f", str(config))
    for i in [0, 1]:
        module = f"console[{i}].app[0]"
        compare(result, module, sentencesReceived=1, sentencesDisplayed=expected,
                sentencesRejected=1 - expected, displayAgeSamples=0, socketErrors=0)
        require((module, "meanDisplayAgeSeconds") not in result, "Unexpected age for a wire-only datagram")


def bridge(directory, mode):
    result = run(directory, mode, "Bridge", 180)
    count = result["recorder", "emittedSentences"]
    require(count > 0, "Radio produced no received AIS sentences")
    compare(result, "adapter.app[0]", sentencesSent=count)
    for i in [0, 1]:
        compare(result, f"console[{i}].app[0]", sentencesReceived=count, sentencesRejected=0,
                sentencesDisplayed=count, displayAgeSamples=count, socketErrors=0)
    delay = result["console[0].app[0]", "meanDisplayAgeSeconds"]
    require(0 < delay < 0.001, "Unexpected Ethernet transit time")
    compare(result, "console[1].app[0]", meanDisplayAgeSeconds=delay + 0.5)
    print(f"Bridge displayed {count:g} sentences per console with a 500 ms age difference")

    wire = b"UdPbC\x00\\s:AI0001*40\\!AIVDM,1,1,,A,15Muq?P0000G?t@E>4p@0?wT0<0l,0*4B\r\n"
    raw_bridge(directory, mode, "RawBridge", wire, 1)
    raw_bridge(directory, mode, "BadSentence", wire.replace(b"*4B", b"*4A"), 0)
    raw_bridge(directory, mode, "BadSource", wire.replace(b"*40", b"*41"), 0)


def boundaries(directory, mode):
    # XML whitespace after the root keeps this a valid GML file at the
    # exact VDE application-byte limit. Allow time for all fragments.
    maximum = directory / "maximum.gml"
    maximum.write_bytes((HERE / "issue.gml").read_bytes().ljust(65535, b" "))
    override = f"""--*.shore[0].terApp.schedule=xml("<service><send at='120s' to='224990081' file='{maximum}'/></service>")"""
    result = run(directory, mode, "Passage-maximum", 720, override, "--*.shore[0].terApp.lifetime=180s")
    compare(result, "shore[0].terApp", requestsSucceeded=1, datasetBytesSubmitted=65535)
    compare(result, "ship.terApp", datasetsReceived=1, warningsAccepted=1)

    oversized = directory / "oversized.gml"
    oversized.write_bytes(b"x" * 65536)
    broken = directory / "broken.gml"
    broken.write_text((HERE / "cancel.gml").read_text().replace('href="#header"', 'href="#absent"'))
    for path, error in [(oversized, "1..65535 byte VDE segment"), (broken, "Invalid S-124 cancellation reference")]:
        override = f"""--*.shore[0].terApp.schedule=xml("<service><send at='120s' to='224990081' file='{path}'/></service>")"""
        run(directory, mode, "Passage-" + path.stem, 720, override, error=error)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    parser.add_argument("--schema", type=Path, help="Local IHO 124_2.0.0.xsd with imports resolved (requires lxml)")
    args = parser.parse_args()
    directory = Path(tempfile.mkdtemp(prefix="ardora-services-"))
    print(directory, flush=True)
    for name, publication in [("issue", "08:04:00"), ("other-agency", "08:04:00"), ("cancel", "08:06:40")]:
        path = HERE / (name + ".gml")
        doc = ElementTree.parse(path)
        require(doc.findtext(".//{*}publicationTime") == f"2026-06-14T{publication}Z", f"{name} reference time changed")
        if args.schema:
            from lxml import etree
            etree.XMLSchema(file=str(args.schema)).assertValid(etree.parse(str(path)))
    warnings(directory, args.mode)
    handover(directory, args.mode)
    congestion(directory, args.mode)
    routes(directory, args.mode)
    bridge(directory, args.mode)
    boundaries(directory, args.mode)
    print(f"Passed 24 scenarios, the 65535-byte boundary and 2 rejection controls in {args.mode}")


if __name__ == "__main__":
    main()
