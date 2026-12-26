"""Check native sensor and VDE controls in campaign output."""
import csv
import json
from pathlib import Path
import re
import struct
import sys


def verify(output):
    rows = json.loads((output / "results.json").read_text())
    if any(row["status"] or "error" in row for row in rows):
        raise ValueError("Campaign failed")
    paths = {r["config"]: output / r["directory"] for r in rows}
    for case, expected in (("ReefFixed", [64, 65, 68, 69, 70, 73, 74]),
                           ("ReefAdaptive", [64, 68, 69, 73]),
                           ("ReefExtrema", [64, 65, 68, 69, 70, 73])):
        with (paths[case] / f"{case}-0.csv").open() as stream:
            records = list(csv.DictReader(stream))
        sent = {r["recordHex"]: float(r["timeSeconds"]) for r in records
                if r["kind"] == "sent" and r["origin"] == "42"}
        received = {r["recordHex"] for r in records if r["kind"] == "received"}
        values = {wire: struct.unpack(">d", bytes.fromhex(wire)[-8:])[0] for wire in sent}
        peak = max(values.values())
        if list(sent.values()) != expected or peak != (16.3 if case == "ReefAdaptive" else 16.5):
            raise ValueError((case, sent, peak))
        missing = sent.keys() - received
        if missing:
            raise ValueError(f"{case} lost {len(missing)} source records before shore")
        print(case, len(sent), peak, len(received.intersection(sent)),
              max(values[w] for w in received.intersection(sent)))
    # VdeServiceResult values from VdeServiceRequest.msg, in request order.
    success, interrupted, no_allocation = 0, 4, 9
    cases = {
        "TerrestrialCoverage": ([35], [interrupted]),
        "TerrestrialBursts": ([35, 37, 39, 49, 51, 53, 63], [success, success, interrupted] + [no_allocation] * 4),
    }
    for case, (times, results) in cases.items():
        log = (paths[case] / "simulation.log").read_text()
        sender = r"VdesCoastalShowcase\.ship\[0\]\.terApp\] "
        sent = re.findall(r"^\[([\d.]+)\|" + sender + r"Submitted VDE request (\d+) ", log, re.M)
        done = re.findall(r"^\[([\d.]+)\|" + sender + r"VDE request (\d+) completed with result (\d+)$", log, re.M)
        if [(int(i), float(t)) for t, i in sent] != list(enumerate(times, 1)):
            raise ValueError(f"{case} unexpected submissions {sent}")
        if sorted((int(i), int(result)) for _, i, result in done) != list(enumerate(results, 1)):
            raise ValueError(f"{case} unexpected completions {done}")
        for timestamp, request, result in done:
            time = float(timestamp)
            if not times[int(request) - 1] <= time <= 190 or (int(result) == interrupted and time != 60):
                raise ValueError(f"{case} request {request} completed at unexpected time {time}")
        scalars = next(paths[case].glob("*.sca")).read_text()
        for field in (f"attr configname {case}", "attr runnumber 0", "attr seedset 1", "config sim-time-limit 190s"):
            if field not in scalars.splitlines():
                raise ValueError(f"{case} expected {field}")
        counts = dict(re.findall(r"scalar \S+\.ship\[0\]\.terApp requests(\w+) (\d+)$", scalars, re.M))
        if (int(counts["Submitted"]), int(counts["Completed"]), int(counts["Succeeded"])) != (
                len(times), len(results), results.count(success)):
            raise ValueError(f"{case} unexpected request counters {counts}")
        print(case, counts)


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
