#!/usr/bin/env python3
"""Exercise the S-124, route upload and simulated Ethernet profiles."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
import math
from pathlib import Path
import subprocess
import tempfile
from xml.etree import ElementTree

HERE = Path(__file__).resolve().parent
LAUNCHER = HERE.parents[1] / "bin/ardora"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def run(directory, mode, config, limit, *options, error=None):
    name = config.split("-")[0]
    target = directory / config
    target.mkdir()
    with (target / "run.log").open("w") as log:
        proc = subprocess.run([LAUNCHER, "--" + mode, "-u", "Cmdenv", "-c", name, "-r", "0",
                               f"--result-dir={target}", *options], cwd=HERE, stdout=log, stderr=subprocess.STDOUT)
    output = (target / "run.log").read_text()
    if error:
        require(proc.returncode != 0 and error in output, f"{config} expected {error}")
        return
    require(proc.returncode == 0 and f"Simulation time limit reached -- at t={limit}s" in output
            and "Calling finish()" in output, f"{config} did not finish normally")
    scalar_file, = target.glob("*.sca")
    lines = scalar_file.read_text().splitlines()
    for attr in [f"configname {name}", "runnumber 0", "seedset 0"]:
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


def routes(directory, mode):
    for config, receipts in [("Routes", 2), ("NoReceipt", 0)]:
        result = run(directory, mode, config, 190)
        compare(result, "shore[0].terApp", uploadsDelivered=2, uploadsOpened=receipts)
        compare(result, "ship.terApp", routesInstalled=1, staleRoutes=1, routeEdition=2,
                waypoints=2, destinationLatitude=43.363, destinationLongitude=-8.394)
        print(f"{config} opened receipts {receipts}, destination from edition 2")


def bridge(directory, mode):
    result = run(directory, mode, "Bridge", 180)
    count = result["recorder", "emittedSentences"]
    require(count > 0, "Radio produced no received AIS sentences")
    compare(result, "adapter.app[0]", sentencesSent=count)
    for i in [0, 1]:
        compare(result, f"console[{i}].app[0]", sentencesReceived=count, sentencesRejected=0, sentencesDisplayed=count)
    delay = result["console[0].app[0]", "meanDisplayAgeSeconds"]
    require(0 < delay < 0.001, "Unexpected Ethernet transit time")
    compare(result, "console[1].app[0]", meanDisplayAgeSeconds=delay + 0.5)
    print(f"Bridge displayed {count:g} sentences per console with a 500 ms age difference")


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
    bad = directory / "bad.xml"
    bad.write_text((HERE / "route2.xml").read_text().replace('href="#end"', 'href="#missing"'))
    override = f"""--*.shore[0].terApp.uploads=xml("<uploads><upload at='60s' file='{bad}'/></uploads>")"""
    run(directory, mode, "Routes-bad", 190, override, error="Unresolved route reference")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    parser.add_argument("--schema", type=Path, help="Local IHO 124_2.0.0.xsd with imports resolved (requires lxml)")
    args = parser.parse_args()
    directory = Path(tempfile.mkdtemp(prefix="ardora-services-"))
    print(directory, flush=True)
    for name, publication in [("issue", "08:04:00"), ("cancel", "08:06:40")]:
        path = HERE / (name + ".gml")
        doc = ElementTree.parse(path)
        require(doc.findtext(".//{*}publicationTime") == f"2026-06-14T{publication}Z", f"{name} reference time changed")
        if args.schema:
            from lxml import etree
            etree.XMLSchema(file=str(args.schema)).assertValid(etree.parse(str(path)))
    warnings(directory, args.mode)
    routes(directory, args.mode)
    bridge(directory, args.mode)
    boundaries(directory, args.mode)
    print(f"Passed 9 scenarios, the 65535-byte boundary and 3 rejection controls in {args.mode}")


if __name__ == "__main__":
    main()
