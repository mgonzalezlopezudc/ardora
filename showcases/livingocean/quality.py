# SPDX-License-Identifier: LGPL-3.0-or-later
"""Replay buoy admissions through the Living Ocean dissolved oxygen checks."""

import argparse
import csv
from decimal import Decimal
import json
import math
from pathlib import Path
import struct


STATIONS = Path(__file__).with_name("stations.json")
PASS, UNEVALUATED, SUSPECT, FAIL, MISSING = 1, 2, 3, 4, 9
LAST = 40
SECOND = 10**9
RECORD = struct.Struct(">BIQQHBBQd")


def registry(path):
    metadata = json.loads(Path(path).read_text())
    stations = {}
    if metadata["profile"] != "ardora-oxygen-1":
        raise ValueError("Unknown metadata profile")
    for site in metadata["sites"]:
        source, sensor = site["sourceId"], site["sensor"]
        uid = sensor["uniqueId"]
        if (type(source) is not int or source not in (1, 2, 3) or source in stations
                or not isinstance(uid, str) or not uid.startswith("urn:") or uid in stations.values()
                or site["positionM"] != [(source - 1) * 10, 0, -150]
                or sensor["type"] != "PhysicalComponent"
                or sensor["outputs"] != [{"name": "oxygen", "type": "Quantity",
                                           "definition": "urn:ardora:dissolved-oxygen", "uom": {"code": "mg/L"}}]):
            raise ValueError("Invalid or duplicate Living Ocean oxygen station")
        stations[source] = uid
    policy = metadata["sitePolicy"]
    if (len(stations) != 3 or any(type(x) not in (int, float) or not math.isfinite(x) for x in policy.values())
            or not 0 < policy["maxDelaySeconds"] <= 5
            or not 0 <= policy["spikeSuspectMgL"] < policy["spikeFailMgL"]
            or not policy["flatToleranceMgL"] > 0
            or type(policy["flatSuspectSamples"]) is not int or type(policy["flatFailSamples"]) is not int
            or not 2 <= policy["flatSuspectSamples"] < policy["flatFailSamples"] <= LAST + 1):
        raise ValueError("Incomplete stations or invalid site thresholds")
    return stations, policy


def admissions(path, stations, delay):
    # The experiment has exactly 123 possible identities. A fixed slot per
    # identity also retains late bytes for audit without reopening a decision.
    slots = {}
    records = set()
    previous = Decimal(0)
    with Path(path).open(newline="") as stream:
        rows = csv.DictReader(stream)
        if rows.fieldnames != ["kind", "origin", "timeSeconds", "recordHex", "total"]:
            raise ValueError("Expected MarineObservationRecorder capture")
        for row in rows:
            if row["kind"] != "ingress0":
                continue
            raw = row["recordHex"]
            if len(raw) != RECORD.size * 2:
                raise ValueError("Expected one 41-byte oxygen record")
            version, source, sequence, t, size, fmt, unit, sample, value = RECORD.unpack(bytes.fromhex(raw))
            if ((version, size, fmt, unit) != (1, 18, 1, 2) or not math.isfinite(value)
                    or (value == 0 and math.copysign(1, value) < 0)):
                raise ValueError("Invalid v1 oxygen reading or unit")
            arrival = Decimal(row["timeSeconds"])
            if (source not in stations or sample > LAST or t != sample * SECOND or not arrival.is_finite()
                    or arrival < sample or arrival < previous or arrival > 45):
                raise ValueError("Unknown source, invalid cadence or unordered buoy timestamp")
            previous = arrival
            if (source, sequence) in records or (source, sample) in slots:
                raise ValueError("Duplicate buoy admission")
            records.add((source, sequence))
            slots[source, sample] = {
                "recordSequence": sequence, "timeSeconds": row["timeSeconds"], "oxygenMgL": value,
                "recordHex": raw, "status": "late" if arrival - sample > delay else "present",
            }
    return slots


def value_flags(values, i, policy):
    current = values[i]
    if current is None:
        return MISSING, MISSING
    spike = UNEVALUATED
    if 0 < i < LAST and values[i - 1] is not None and values[i + 1] is not None:
        deviation = abs(current - (values[i - 1] / 2 + values[i + 1] / 2))
        if deviation > policy["spikeFailMgL"]:
            spike = FAIL
        elif policy["spikeSuspectMgL"] < deviation < policy["spikeFailMgL"]:
            spike = SUSPECT
        else:
            spike = PASS

    flat = UNEVALUATED
    for count, flag in [(policy["flatFailSamples"], FAIL), (policy["flatSuspectSamples"], SUSPECT)]:
        window = values[max(0, i - count + 1):i + 1]
        if len(window) == count and None not in window:
            if all(abs(current - v) < policy["flatToleranceMgL"] for v in window):
                flat = SUSPECT if current == 0 else flag
                break
            flat = PASS
    return spike, flat


def process(observations_path, output_path, stations_path=STATIONS):
    """Return one row per expected acquisition and write the same rows to CSV."""
    stations, policy = registry(stations_path)
    slots = admissions(observations_path, stations, Decimal(str(policy["maxDelaySeconds"])))
    output = []
    for source, uid in sorted(stations.items()):
        samples = [slots.get((source, i), {"recordSequence": "", "timeSeconds": "", "oxygenMgL": "",
                                          "recordHex": "", "status": "missing"}) for i in range(LAST + 1)]
        values = [r["oxygenMgL"] if r["status"] == "present" else None for r in samples]
        for i, record in enumerate(samples):
            spike, flat = value_flags(values, i, policy)
            output.append({"sourceId": source, "uniqueId": uid, "sampleSequence": i,
                           "acquisitionNs": i * SECOND, **record,
                           "gap": FAIL if values[i] is None else PASS, "spike": spike, "flat": flat})
    with Path(output_path).open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=output[0].keys())
        writer.writeheader()
        writer.writerows(output)
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("observations")
    parser.add_argument("output")
    parser.add_argument("--stations", default=STATIONS)
    args = parser.parse_args()
    process(args.observations, args.output, args.stations)
