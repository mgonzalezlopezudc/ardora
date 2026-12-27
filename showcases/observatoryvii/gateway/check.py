#!/usr/bin/env python3
"""Check original observation bytes at each native scenario handoff and sink."""
import csv
import struct
import sys
from pathlib import Path

root = Path(sys.argv[1])
for case in ("AcousticSequence", "AcousticMissed"):
    def read(suffix):
        with (root / f"{case}{suffix}.csv").open(newline="") as stream:
            return list(csv.DictReader(stream))

    scalars = (root / f"{case}.sca").read_text().splitlines()
    for name, count in (("accepted", 1), ("udpSubmitted", int(case == "AcousticSequence"))):
        if not (f"scalar UnifiedObservation.gateway.agent {name} {count}" in scalars):
            raise ValueError("unexpected bundle submission count")
    direct, dtn = read(""), read("-dtn")
    expected = {str(i): struct.pack("!BIQQH10s", 1, 42, i, (63 + 3*i)*10**9,
                                    10, b"1234567890").hex() for i in range(4)}
    for rows in (direct, dtn):
        end = 126 if case == "AcousticMissed" else 123
        if not (rows[-1]["event"] == "finished" and int(rows[-1]["time_ticks"]) == end*10**12):
            raise ValueError("unexpected simulation horizon")
        if not (all(r["scale_exp"] == "-12" for r in rows)):
            raise ValueError("unexpected time scale")
        for event in ("sent", "admission", "handoff"):
            selected = [r for r in rows if r["event"] == event]
            if not ([r["sequence"] for r in selected] == list(expected)):
                raise ValueError((case, event))
            if not (all(r["source_id"] == "42" and r["wire_hex"] == expected[r["sequence"]] for r in selected)):
                raise ValueError("unexpected observation bytes")
        if not ([r["bearer"] for r in rows if r["event"] == "sent"] == ["acoustic"]*4):
            raise ValueError("unexpected acoustic source")
        if not ([r["bearer"] for r in rows if r["event"] == "handoff"] == ["udp", "ter", "sat", "dtn"]):
            raise ValueError("unexpected selected route")
        if not ([r["ready_mask"] for r in rows if r["event"] == "handoff"] == ["1", "2", "4", "8"]):
            raise ValueError("unexpected availability mask")
        for row in (r for r in rows if r["event"] == "receipt"):
            if not (row["source_id"] == "42" and row["wire_hex"] == expected[row["sequence"]]):
                raise ValueError("unexpected received record")
    if not ([r["sequence"] for r in direct if r["event"] == "receipt"] == ["0", "1", "2"]):
        raise ValueError("unexpected direct sink identities")
    receipts = [r for r in dtn if r["event"] == "receipt"]
    if not ([r["sequence"] for r in receipts] == (["3"] if case == "AcousticSequence" else [])):
        raise ValueError("unexpected DTN sink identities")
    if receipts:
        if not (82*10**12 < int(receipts[0]["time_ticks"]) < 83*10**12):
            raise ValueError("unexpected contact time")
    print(f"{case}: acoustic bytes, selection, and shore receipts verified")

# Mapping tests use the bytes actually delivered by the native run.
from map_receipts import map_wire
with (root / "AcousticSequence-dtn.csv").open(newline="") as stream:
    record = next(r for r in csv.DictReader(stream) if r["event"] == "receipt")
mapped = map_wire(record["wire_hex"], 946684800, "temperature-stream")
if not (mapped["phenomenonTime"] == "2000-01-01T00:01:12.000000000Z"):
    raise ValueError("unexpected phenomenon time")
if not (mapped["result"] == "MTIzNDU2Nzg5MA=="):
    raise ValueError("unexpected result encoding")
if not (mapped["parameters"]["ardoraSequence"] == "3"):
    raise ValueError("unexpected sequence parameter")
for invalid in ("", "00" + record["wire_hex"][2:], record["wire_hex"][:-2]):
    try:
        map_wire(invalid, 946684800, "x")
    except ValueError:
        pass
    else:
        raise AssertionError("invalid wire accepted")
print("Receipt mapping: identity, simulation epoch, payload and malformed input verified")

for case, rescue in (("SatelliteRescue", True), ("SatelliteClosed", False)):
    with (root / f"{case}.csv").open(newline="") as stream:
        rows = list(csv.DictReader(stream))
    scalars = (root / f"{case}.sca").read_text().splitlines()
    sent = [r for r in rows if r["event"] == "sent"]
    if (len(sent) != 1 or sent[0]["bearer"] != "optical" or sent[0]["wire_hex"] != expected["0"]
            or "scalar UnifiedObservation.source.app[0] acousticCopies 1" not in scalars):
        raise ValueError(f"{case} expected one optical original and one acoustic copy")
    if any(r["scale_exp"] != "-12" for r in rows):
        raise ValueError("unexpected replica time scale")
    copies = [r for r in rows if r["event"] == "admission"]
    handoffs = [r for r in rows if r["event"] == "handoff"]
    receipts = [r for r in rows if r["event"] == "receipt"]
    if not (len(copies) == 2 and len(receipts) == int(rescue)):
        raise ValueError("unexpected replicated observations")
    if not ([r["bearer"] for r in handoffs] == ["ter", "sat" if rescue else "ter"]):
        raise ValueError("unexpected diverse routes")
    first, second = [int(r["time_ticks"]) for r in handoffs]
    if first != 64*10**12 or not (first < second < 65*10**12):
        raise ValueError("out-of-window handoff")
    if rescue and (second-first != 10**6 or not 96*10**12 < int(receipts[0]["time_ticks"]) < 97*10**12):
        raise ValueError("unexpected satellite timing")
    if not (all(r["wire_hex"] == expected["0"] for r in copies + handoffs + receipts)):
        raise ValueError("unexpected replica wire identity")
    if not (rows[-1]["event"] == "finished" and int(rows[-1]["time_ticks"]) == 123*10**12):
        raise ValueError("unexpected replica horizon")
    print(case, "terrestrial shore loss and satellite availability verified")
