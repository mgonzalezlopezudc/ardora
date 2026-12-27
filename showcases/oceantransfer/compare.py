# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare raw acoustic UDP runs. Add --miot for the optional CoAP Block2 pair."""

import argparse
import json
from pathlib import Path
import subprocess

from check import HERE, OBJECT, Run, check

PARITY = {"Parity": "01234", "EraseOne": "0234", "EraseTail": "0124", "EraseTwo": "034", "Unprotected": "023"}


def verify(r):
    sensor, sink = "sensor.app[0]", "sink.app[0]"
    case = r.case
    if case.startswith("Block2"):
        retry = int(case == "Block2Loss")
        check(r.scalars[sink, "requestCompleted:count"], 1)
        check(r.scalars[sink, "requestFailed:count"], 0)
        check(r.scalars[sink, "retransmission:count"], retry)
        check(r.scalars[sensor, "duplicateReceived:count"], retry)
        check(r.values(sink, "deliveredOctet"), [-1] + OBJECT)
        receipt = r.vector(sink, "deliveredOctet")[0][0]
        forward = [156] + [153] * (3 + retry) + [113]
        reverse = [19] + [21] * (4 + retry)
    elif case in PARITY:
        received = list(map(int, PARITY[case]))
        repair = case in ("EraseOne", "EraseTail")
        success = len(received) >= 4
        check(r.values(sink, "blockReceived"), received)
        check(r.scalars[sink, "delivered"], int(success))
        check(r.scalars[sink, "recovered"], int(repair))
        check(r.scalars[sink, "checksumFailures"], 0)
        check(r.values(sink, "deliveredOctet"), OBJECT if success else [])
        receipt = r.vector(sink, "deliveredOctet")[0][0] if success else None
        check(receipt, (3024000000 if repair else 2560000000) if success else None)
        forward = [217, 217, 217, 137] + ([] if case == "Unprotected" else [217])
        reverse = []
    else:
        retry = case == "SelectiveLoss"
        check(r.values(sensor, "segmentSent"), [0, 1, 2, 3] + ([1] if retry else []))
        check(r.values(sink, "segmentReceived"), [0, 2, 3, 1] if retry else [0, 1, 2, 3])
        check(r.scalars[sensor, "confirmed"], 1)
        check(r.scalars[sink, "objectReceived:count"], 1)
        receipt, length = r.vectors[sink, "objectReceived:vector(packetBytes)"][0]
        check(length, 600)
        check(r.values(sink, "deliveredOctet"), OBJECT)
        forward = [217, 217, 217, 137] + ([217] if retry else [])
        reverse = [33, 33] if retry else [33]
    airtime = 0
    for host, sizes in [("sensor", forward), ("sink", reverse)]:
        frames = r.vectors[host + ".wlan[0].mac", "sentDownPk:vector(packetBytes)"]
        check([n for _, n in frames], [n + 51 for n in sizes])
        states = r.vector(host + ".wlan[0].radio", "transmissionState")
        durations = [states[i+1][0] - t for i, (t, mode) in enumerate(states) if mode == 2]
        check(durations, [100000000 + 800000 * (size + 63) for size in sizes])
        airtime += sum(durations)
    return dict(receiptNs=receipt, airtimeNs=airtime, sensorFrames=len(forward), sinkFrames=len(reverse))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    parser.add_argument("--miot", action="store_true")
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True)
    results = {}
    for case in ["Selective", "SelectiveLoss", *PARITY] + (["Block2", "Block2Loss"] if args.miot else []):
        trial = output / case
        trial.mkdir()
        command = ["ardora", "--" + args.mode]
        if case.startswith("Block2"):
            command.append("--miot")
        command.extend(["-u", "Cmdenv", "-f", "comparison.ini", "-c", case, "-r", "0", "--result-dir=" + str(trial)])
        with (trial / "run.log").open("w") as log:
            subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True)
        check("Simulation time limit reached -- at t=20s," in (trial / "run.log").read_text(), True)
        results[case] = verify(Run(trial, case))
        print(case, results[case], flush=True)
    (output / "results.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
