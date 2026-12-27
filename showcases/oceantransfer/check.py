# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run deterministic ocean transfer and power trials. Preserve raw evidence per run."""

import argparse
from decimal import Decimal
import json
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
NS = 10**9
OBJECT = list(b"0123456789ABCDEFGHIJ" * 30)
# Sent indices, selected interfaces per burst, progress at source, receiver reply outcomes.
TRANSFERS = {
    "Transfer": ("0123", "1", "4", "1"),
    "StopAndWait": ("0123", "1111", "1234", "0001"),
    "MissingMiddle": ("01231", "11", "34", "01"),
    "MissingLast": ("01233", "11", "34", "01"),
    "MissingBurst": ("01233012", "111", "14", "01"),
    "ReceiverRestart": ("01233", "11", "4", "1"),
    "SenderCrash": ("010123", "11", "4", "01"),
    "MissingSuccess": ("01233", "11", "4", "11"),
    "NoRetries": ("0123", "11", "", "1"),
    "ExactExpiry": ("0123", "1", "", ""),
    "LateSuccess": ("0123", "1", "", "1"),
    "Handover": ("0123", "01", "24", "01"),
    "Induction": ("0123", "02", "24", "01"),
    "Interrupted": ("01", "0", "2", "0"),
    "LostProgress": ("01123", "011", "24", "001"),
    "LateOptical": ("01123", "001", "24", "001"),
    "Restart": ("010123", "011", "224", "001"),
    "AcousticOnly": ("0123", "11", "24", "01"),
}
WAKE = {"Wake", "EarlyData", "WrongAddress", "MissedCall", "FalseWake", "Scheduled"}
HARVEST = {"Harvest", "NoHarvest"}


def check(actual, expected):
    if actual != expected:
        raise ValueError(f"observed {actual!r}, expected {expected!r}")


class Run:
    def __init__(self, path, case):
        self.case = case
        self.vectors, self.scalars, self.parameters = {}, {}, {}
        ids = {}
        for line in (path / f"{case}-#0.vec").read_text().splitlines():
            parts = line.split()
            if not parts:
                continue
            if parts[0] == "vector":
                key = parts[2].split(".", 1)[-1], parts[3]
                ids[parts[1]] = self.vectors[key] = []
            elif parts[0] in ids:
                ids[parts[0]].append((int(Decimal(parts[2]) * NS), float(parts[3])))
        lines = (path / f"{case}-#0.sca").read_text().splitlines()
        for attr in [f"attr configname {case}", "attr runnumber 0", "attr seedset 0"]:
            check(attr in lines, True)
        for line in lines:
            if line.startswith(("scalar ", "par ")):
                kind, module, name, value = line.split(maxsplit=3)
                key = module.split(".", 1)[-1], name
                if kind == "scalar" and not name.startswith('"'):
                    self.scalars[key] = float(value)
                elif kind == "par":
                    self.parameters[key] = value

    def vector(self, module, metric):
        return self.vectors[module, metric + ":vector"]

    def values(self, module, metric):
        return [int(value) for _, value in self.vector(module, metric)]


def transfer(r):
    case = r.case
    sender, receiver = "surveyor.app[0]", "logger.app[0]"
    indices, bearers, progress, replies = TRANSFERS[case]
    for module, name, expected in [(sender, "segmentSent", indices), (sender, "bearerSelected", bearers),
                                   (sender, "progress", progress), (receiver, "replyStatus", replies)]:
        check(r.values(module, name), list(map(int, expected)))
    delivered = int(case not in {"Interrupted", "ExactExpiry"})
    expired = case in {"Interrupted", "ExactExpiry", "LateSuccess"}
    confirmed = int(not expired and case != "NoRetries")
    check(r.scalars[sender, "confirmed"], confirmed)
    check(r.scalars[sender, "expired"], int(expired))
    check(r.scalars[sender, "retryExhausted"], int(case == "NoRetries"))
    check(r.scalars[sender, "timeouts"], int(case in {
        "MissingSuccess", "ReceiverRestart", "NoRetries", "MissingBurst", "LostProgress", "LateOptical"}))
    check(r.scalars[receiver, "objectReceived:count"], delivered)
    check(r.scalars[receiver, "lateSegments"], int(case == "ExactExpiry"))
    check(r.scalars[receiver, "expiredIncomplete"], 1 - delivered + int(case == "SenderCrash"))
    check(r.scalars[receiver, "duplicates"], {
        "ReceiverRestart": 1, "MissingSuccess": 1, "Restart": 2, "LostProgress": 1, "LateOptical": 1}.get(case, 0))
    receipt = r.vectors[receiver, "objectReceived:vector(packetBytes)"]
    check(r.values(receiver, "deliveredOctet"), OBJECT * delivered)
    check([size for _, size in receipt], [600] * delivered)

    # Reconstruct every frame independently of the radio state vectors, including probes.
    expected = []
    decisions = dict(r.vector(sender, "bearerSelected"))
    for time, index in r.vector(sender, "segmentSent"):
        if time in decisions:
            bearer = int(decisions[time])
        expected.append((time, bearer, 188 if index == 3 else 268))
    forward, reverse, probes, echoes, airtime = [], [], 0, 0, 0
    for host in ("surveyor", "logger"):
        for i, medium in enumerate(("radioMedium", "acousticMedium", "inductionMedium")):
            interface = f"{host}.wlan[{i}]"
            mac = interface + ".mac"
            mtu = int(r.parameters[mac, "mtu"].removesuffix("B"))
            limit = Decimal(r.parameters[medium + ".mediumLimitCache", "maxTransmissionDuration"][:-1]) * NS
            check(mtu >= 245, True)
            frames = r.vectors[mac, "sentDownPk:vector(packetBytes)"]
            states = r.vector(interface + ".radio", "transmissionState")
            periods = [(t, states[k+1][0] - t) for k, (t, state) in enumerate(states) if state == 2]
            check(len(periods), len(frames))
            for (time, size), (start, duration) in zip(frames, periods):
                check(start, time)
                check(duration, (100000000 if i == 1 else 0) + (size * 8 + 96) * [1000, 100000, 10000][i])
                check(duration <= limit and size - 23 <= mtu, True)
                airtime += duration
                if size == 59:
                    if host == "surveyor":
                        probes += 1
                    else:
                        echoes += 1
                elif host == "surveyor":
                    forward.append((time, i, size))
                else:
                    reverse.append((time, i, size))
    if case == "SenderCrash":
        # UDP port unreachable while the sender is down. Count its ICMP frame as airtime.
        expected.insert(2, (3600800000, 1, 79))
    check(sorted(forward), expected)
    # Each feedback datagram returns on the interface used for the preceding burst.
    replies = [(t, max(frame for frame in forward if frame[0] < t)[1], 84)
               for t, _ in r.vector(receiver, "replyStatus")]
    check(sorted(reverse), replies)
    check(probes, r.scalars[sender, "probes"])
    mobile = case in {"Handover", "Induction", "Interrupted", "LostProgress", "LateOptical", "Restart", "AcousticOnly"}
    check(probes, 2 * len(bearers) - bearers.count("0") if mobile and case != "AcousticOnly" else 0)
    check(echoes, bearers.count("0") + bearers.count("2"))
    if mobile:
        check(r.scalars["energyStorage", "residualEnergyCapacity:last"], -40)
    if case == "Transfer":
        check(r.vector(receiver, "segmentReceived"), [(1424000000, 0), (1824000000, 1),
                                                      (2224000000, 2), (2560000000, 3)])
        check(reverse, [(4060000000, 1, 84)])
        check(r.vector(sender, "progress"), [(4336800000, 4)])
    if case == "MissingLast":
        check(reverse[0][0], 3724000000)
    if case in {"MissingBurst", "MissingSuccess"}:
        check(forward[4][0], 5000000000)
    return dict(indices=indices, bearers=bearers, probes=probes, echoes=echoes, airtimeNs=airtime,
                receiptNs=receipt[0][0] if delivered else None, confirmed=confirmed,
                propulsionJ=40 if mobile else 0)


def energy(points):
    # Integrate through the common 2 s horizon, including the final sleep interval.
    check(points[0][0], 0)
    return sum(value * (end - start) / NS for (start, value), (end, _) in
               zip(points, points[1:] + [(2 * NS, 0)]))


def wake(r):
    scheduled = r.case == "Scheduled"
    call = r.case not in {"WrongAddress", "MissedCall"}
    delivery = r.case in {"Wake", "Scheduled"}
    check(r.scalars["sink", "packets:count"], int(delivery))
    if not scheduled:
        check(r.vector("controller", "wake"), [(1204000000, 42)] if call else [])
        check(r.scalars["controller", "wrongAddress"], int(r.case == "WrongAddress"))
    check([t for t, mode in r.vector("receiver", "radioMode") if mode == 2], [1254000000] if call else [])
    starts = [t for t, state in r.vector("transmitter", "transmissionState") if state == 2]
    shift = -1 if r.case == "EarlyData" else 1
    check([t + 100000000 for t in starts], [] if r.case == "FalseWake" else [1254000000 + shift])
    modem = energy(r.vector("receiver.energyConsumer", "powerConsumption"))
    detector = 0 if scheduled else energy(r.vector("detector.energyConsumer", "powerConsumption"))
    total = energy(r.vector("supply", "powerConsumption"))
    check(round(total - modem - detector, 12), 0)
    if delivery:
        check(round(modem, 9), 0.0376)
        check(round(detector, 9), 0 if scheduled else 0.002404)
    radiated = 0
    for radio, expected in [("wakeTx", 104000000), ("transmitter", 300000000 if starts else 0)]:
        states = r.vector(radio, "transmissionState")
        airtime = sum(states[i + 1][0] - t for i, (t, mode) in enumerate(states) if mode == 2)
        check(airtime, expected)
        watts = float(r.parameters[radio + ".transmitter.analogModel", "power"].removesuffix("W"))
        check(watts, 1e-20 if radio == "wakeTx" and r.case == "MissedCall" else 1e-6)
        radiated += watts * (airtime / NS)
    return dict(delivered=delivery, falseTriggers=int(r.case == "FalseWake"), missedCalls=int(r.case == "MissedCall"),
                modemJ=modem, detectorJ=detector, receiverJ=total, radiatedJ=radiated)


def harvest(r):
    enabled = r.case == "Harvest"
    check(r.vector("controller", "powered"), [(0, 1), (8 * NS, 0), (10 * NS, 1)] if enabled else [(0, 1), (4 * NS, 0)])
    if enabled:
        store = dict(r.vector("store", "residualEnergyCapacity"))
        check([store[t * NS] for t in (1, 3, 8, 10)], [6, 6, 1, 3])
        check(dict(r.vector("controller", "spill"))[3 * NS], 2)
    result = {k: r.scalars["controller", k] for k in ("residualJ", "consumedJ", "generatedJ", "spillJ")}
    check(list(result.values()), [4, 9, 10, 2] if enabled else [1, 4, 0, 0])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True)
    results = {}
    for case in [*TRANSFERS, *sorted(WAKE), *sorted(HARVEST)]:
        trial = output / case
        trial.mkdir()
        ini, horizon, verify = (("harvest.ini", 11, harvest) if case in HARVEST else
                                ("power.ini", 2, wake) if case in WAKE else ("omnetpp.ini", 20, transfer))
        command = ["ardora", "--" + args.mode, "-u", "Cmdenv", "-f", ini, "-c", case, "-r", "0",
                   "--result-dir=" + str(trial)]
        print(case, flush=True)
        with (trial / "run.log").open("w") as log:
            subprocess.run(command, cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True)
        check(f"Simulation time limit reached -- at t={horizon}s," in (trial / "run.log").read_text(), True)
        results[case] = verify(Run(trial, case))
        (output / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print(f"Passed {len(results)} trials")


if __name__ == "__main__":
    main()
