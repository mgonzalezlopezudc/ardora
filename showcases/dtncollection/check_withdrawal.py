#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare source decisions, UDP arrivals and unique delivery after a contact withdrawal."""

import argparse
from decimal import Decimal
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
LAUNCHER = HERE.parents[1] / "bin/ardora"
# One application byte in a 59-byte bundle. The wired path adds IPv4, UDP
# and PPP framing and serializes at 1 Mbps before 1 ms propagation.
WIRE_NS = (59 + 28 + 7) * 8 * 1000 + 1_000_000
# Expected times in seconds of sensor submissions, then relay submissions.
CASES = {
    "WithdrawalBaseline": ((5,), (25,)),
    "WithdrawalEarly": ((35,), ()),
    "WithdrawalUnknown": ((5,), ()),
    "WithdrawalDisabled": ((5,), ()),
    "WithdrawalRecovery": ((5, 35), ()),
    "WithdrawalFalseAlarm": ((5, 35), (25,)),
    "WithdrawalExpiry": ((5,), ()),
}


def verify_times(case, path, run_id, submissions):
    ids, samples = {}, {}
    lines = path.read_text().splitlines()
    if [line for line in lines if line.startswith("run ")] != [run_id]:
        raise ValueError(f"{case} scalar and vector runs disagree")
    for line in lines:
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector" and fields[2] == "WithdrawalCollection":
            ids[fields[1]] = fields[3]
            samples[fields[3]] = []
        elif fields[0] in ids:
            samples[ids[fields[0]]].append((Decimal(fields[2]) * 10**9, int(fields[3])))
    for metric, delay in [("submissions:vector", 0), ("arrivals:vector", WIRE_NS)]:
        expected = [(0, 0)] + [(t * 10**9 + delay, i) for i, t in enumerate(sorted(submissions), start=1)]
        if samples.get(metric) != expected:
            raise ValueError(f"{case} {metric} expected {expected}, got {samples.get(metric)}")


def verify(case, directory, source, relay):
    scalar_file, = directory.glob("*.sca")
    lines = scalar_file.read_text().splitlines()
    run_id, = [line for line in lines if line.startswith("run ")]
    verify_times(case, scalar_file.with_suffix(".vec"), run_id, source + relay)
    for field in [f"configname {case}", "runnumber 0", "seedset 0",
                  "network ardora.showcases.dtncollection.WithdrawalCollection"]:
        if f"attr {field}" not in lines:
            raise ValueError(f"{case} missing {field}")
    values = {}
    for line in lines:
        if line.startswith("scalar WithdrawalCollection.") and ".app[0]." in line:
            _, module, metric, value = line.split()
            node = module.split(".", 1)[1].replace(".app[0]", "")
            if (node, metric) in values:
                raise ValueError(f"{case} duplicate scalar {node}.{metric}")
            values[node, metric] = float(value)

    def check(module, **metrics):
        for metric, expected in metrics.items():
            actual = values.get((module, metric))
            if actual != expected:
                raise ValueError(f"{case} {module}.{metric} expected {expected}, got {actual}")

    collected = int(5 in source)
    arrivals = list(relay) + ([35] if 35 in source else [])
    delivered = int(bool(arrivals))
    check("sensor.endpoint", requestedAtNs=10**9, acceptedCreationMs=2000, acceptedSequence=0)
    check("sensor.cla", scheduledRecoveries=len(source) - 1)
    for node, sent, received in [("sensor", len(source), 0), ("relay", len(relay), collected),
                                 ("receiver", 0, len(arrivals))]:
        check(f"{node}.cla", submitted=sent, submittedBytes=59 * sent, received=received,
              refusedTuple=0, socketErrors=0)
        check(f"{node}.agent", udpSubmitted=sent, conflicts=0, storedRecords=0, tombstones=0)
    check("sensor.agent", accepted=1, expired=1)
    check("relay.agent", accepted=collected, expired=collected)
    check("receiver.agent", accepted=delivered, delivered=delivered, duplicates=len(arrivals) - delivered)
    arrival_ns = min(arrivals) * 10**9 + WIRE_NS if arrivals else None
    check("receiver.endpoint", deliveredAtNs=arrival_ns, deliveredCreationMs=2000 if delivered else None,
          deliveredSequence=0 if delivered else None)
    outcome = f"delivered at {arrival_ns / 10**9:.6f} s" if delivered else "no delivery"
    print(f"{case}  sensor sends {len(source)}, shore arrivals {len(arrivals)}, {outcome}")


def run(mode, case, directory, *options, error=None):
    directory.mkdir()
    log = directory / "run.log"
    with log.open("w") as stream:
        result = subprocess.run([LAUNCHER, "--" + mode, "-u", "Cmdenv", "-f", "withdrawal.ini",
                                 "-c", case, "-r", "0", f"--result-dir={directory}", *options],
                                cwd=HERE, stdout=stream, stderr=subprocess.STDOUT)
    output = log.read_text()
    if error:
        if result.returncode == 0 or error not in output:
            raise RuntimeError(f"Expected {error}, see {log}")
    elif result.returncode or "Simulation time limit reached -- at t=45s" not in output or "Calling finish()" not in output:
        raise RuntimeError(f"{case} did not finish normally, see {log}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), default="release")
    args = parser.parse_args()
    root = Path(tempfile.mkdtemp(prefix="ardora-withdrawal-"))
    print(root)
    for case, (source, relay) in CASES.items():
        run(args.mode, case, root / case)
        verify(case, root / case, source, relay)
    for name, ids, diagnostic in [
        ("UnknownId", "missing", "Unknown contact ID in withdrawnContacts"),
        ("DuplicateId", "deliver deliver", "Duplicate withdrawn contact 'deliver'"),
    ]:
        run(args.mode, "WithdrawalBaseline", root / name,
            f'--*.sensor.app[0].cla.withdrawnContacts="{ids}"', error=diagnostic)
    print(f"Passed {len(CASES)} contact withdrawal scenarios and 2 rejection controls in {args.mode}")


if __name__ == "__main__":
    main()
