#!/usr/bin/env python3
"""Check transmission times, offered traffic and application deliveries."""
import argparse
from pathlib import Path


def check_run(directory, network, starts, deliveries, offers=None):
    vectors = next(directory.glob("*.vec")).read_text().splitlines()
    scalars = next(directory.glob("*.sca")).read_text().splitlines()

    def samples(signal):
        prefix = f"{network}.{signal}"
        vector_id, = [line.split()[1] for line in vectors
                      if line.startswith("vector ") and line.split()[2:4] == prefix.split()]
        return [(float(t), float(value)) for line in vectors if line.startswith(vector_id + "\t")
                for _, _, t, value in [line.split()]]

    def check(label, actual, expected):
        if actual != expected:
            raise SystemExit(f"{directory.name} {label}: expected {expected}, got {actual}")

    for sensor, expected in starts.items():
        states = samples(f"{sensor}.wlan[0].radio transmissionState:vector")
        check(sensor + " starts", [t for t, state in states if state == 2], expected)
        if offers:
            packets = samples(f"{sensor}.app[0] packetSent:vector(packetBytes)")
            check(sensor + " offers", packets, [(t, 49) for t in offers[sensor]])
    count, = [int(line.split()[-1]) for line in scalars if line.startswith(
        f"scalar {network}.sink.app[0] packetReceived:count ")]
    check("deliveries", count, deliveries)
    print(f"{directory.name}: starts (s) {starts}, delivered {count}")


parser = argparse.ArgumentParser()
parser.add_argument("root", type=Path)
parser.add_argument("--compare", action="store_true")
args = parser.parse_args()
for config, start in (("Alternating", 6), ("ReferenceAloha", 4), ("ReferenceTdma", 6)):
    check_run(args.root / config, "PointToPoint", {"sensor": [start]}, 1)

if args.compare:
    for config, outcomes in {
        "BothEven": [([2, 10], 2), ([6, 10], 2)],
        "Slots": [([2, 8], 2), ([4, 8], 4)],
        "Assigned": [([4, 8], 4), ([4, 8], 4)],
    }.items():
        for run, (times, count) in enumerate(outcomes):
            check_run(args.root / f"{config}-{run}", "SharedChannel",
                      {"sensorA": [2, 6], "sensorB": times}, count,
                      {"sensorA": [1, 6], "sensorB": [[1.6, 6.6], [2.1, 7.1]][run]})
