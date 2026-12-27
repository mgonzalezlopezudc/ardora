#!/usr/bin/env python3
"""Map captured v1 records to observation candidates; no network access."""
import argparse
import base64
import csv
import datetime as dt
import json
import struct

HEADER = struct.Struct("!BIQQH")


def map_wire(wire_hex, epoch_seconds, datastream_id):
    wire = bytes.fromhex(wire_hex)
    if len(wire) < HEADER.size:
        raise ValueError("short observation")
    version, source, sequence, time_ns, length = HEADER.unpack_from(wire)
    if version != 1 or source == 0 or len(wire) != HEADER.size + length:
        raise ValueError("invalid observation header or length")
    seconds, nanos = divmod(time_ns, 1_000_000_000)
    time = dt.datetime.fromtimestamp(epoch_seconds + seconds, tz=dt.timezone.utc)
    timestamp = time.strftime("%Y-%m-%dT%H:%M:%S") + f".{nanos:09d}Z"
    return {
        "phenomenonTime": timestamp,
        "result": base64.b64encode(wire[HEADER.size:]).decode("ascii"),
        "Datastream": {"@iot.id": datastream_id},
        "parameters": {"ardoraSourceId": source, "ardoraSequence": str(sequence),
                       "payloadEncoding": "base64", "simulationTimeNs": str(time_ns)},
    }


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("csv", help="MarineBearerRecorder CSV for a shore sink")
    p.add_argument("--epoch-seconds", type=int, required=True, help="UTC Unix time at simulation time zero")
    p.add_argument("--datastream-id", required=True, help="existing SensorThings datastream ID")
    args = p.parse_args()
    with open(args.csv, newline="") as stream:
        observations = [map_wire(r["wire_hex"], args.epoch_seconds, args.datastream_id)
                        for r in csv.DictReader(stream) if r["event"] == "receipt"]
    print(json.dumps(observations, indent=2))


if __name__ == "__main__":
    main()
