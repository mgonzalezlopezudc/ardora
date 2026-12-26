#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Exercise ARDORA acoustic relay selection and the optional MIoT applications."""

import argparse
from ipaddress import IPv4Address
import json
import os
from pathlib import Path
import subprocess
import tempfile

from maritime import ROOT, Results, require


def simulate(output, mode, config, ini, horizon, miot=False):
    directory = output / config
    directory.mkdir()
    command = [str(ROOT / "bin/ardora"), "--" + mode]
    if miot:
        command += ["--miot", "-l", str(ROOT / "out/miot-adapter/ArdoraMIoT")]
    command += ["-u", "Cmdenv", "-f", str(ini), "-c", config, "-r", "0", f"--result-dir={directory}"]
    (directory / "command.json").write_text(json.dumps(command))
    log = directory / "simulation.log"
    with log.open("w") as stream:
        status = subprocess.run(command, cwd=ini.parent, stdout=stream, stderr=subprocess.STDOUT).returncode
    require(status == 0 and f"Simulation time limit reached -- at t={horizon}s" in log.read_text(), str(log))
    csv = directory / "results.csv"
    files = [str(path) for ext in ("*.sca", "*.vec") for path in directory.glob(ext)]
    subprocess.run(["opp_scavetool", "export", "-F", "CSV-R", "-x", "precision=17", "-o", csv,
                    "-f", "type =~ scalar OR type =~ vector", *files], check=True, stdout=subprocess.DEVNULL)
    return Results(csv, config, 0)


def integrate(samples, end, transform):
    # Energy storage reports a new power value on state changes. Include
    # the final idle interval up to the common end time for every modem.
    require(samples[0][0] == 0 and samples[-1][0] <= end, "Missing initial state or unexpected horizon")
    return sum((stop - start) * transform(value)
               for (start, value), (stop, _) in zip(samples, samples[1:] + [(end, 0)]))


def carp(output, mode):
    ini = ROOT / "showcases/maritimecarp/omnetpp.ini"
    nodes = ("source", "relayA", "relayB", "sink")
    # Relay choices, delivered sequence numbers, source and relay A ACK timeouts.
    expected = {
        "Carp": ("AAAA", [1, 2, 3, 4], 0, 0),
        "CarpPulse": ("ABBB", [2, 3, 4], 1, 0),
        "DownstreamPulse": ("ABBB", [2, 3, 4], 0, 1),
        "TwoPulses": ("ABBA", [2, 4], 2, 0),
        "UnequalRanks": ("BBBB", [1, 2, 3, 4], 0, 0),
        "SlowLearning": ("BBBB", [2, 3, 4], 1, 0),
        "FastLearning": ("BAAA", [2, 3, 4], 1, 0),
        "NoBid": ("", [], 0, 0),
        "Expiry": ("", [], 0, 0),
    }
    for config in [*expected, "Dbr", "DbrPulse", "Flooding", "FloodingPulse"]:
        run = simulate(output, mode, config, ini, 21)
        source = "source.app[0]"
        sink = "sink.app[0]"
        run.check(source, "sourceSubmitted", 4)
        control_airtime = 0
        if config in expected:
            choices, delivered, missed, downstream = expected[config]
            count = len(delivered)
            run.check(source, "dataSubmitted", len(choices))
            run.check(source, "ackTimeouts", missed)
            run.check("relayA.app[0]", "ackTimeouts", downstream)
            run.check("relayB.app[0]", "ackTimeouts", 0)
            run.check(source, "noRelay", 4 if config == "NoBid" else 0)
            run.check(source, "expired", 4 if config == "Expiry" else 0)
            if choices:
                actual = [int(value) for _, value in run.vector(source, "selectedPeer:vector")]
                addresses = {"A": int(IPv4Address("10.0.0.2")), "B": int(IPv4Address("10.0.0.3"))}
                require(actual == [addresses[name] for name in choices], f"{config} chose {actual}")
                ids = run.vector(sink, "deliveredSequence:vector")
                require([seq for _, seq in ids] == delivered, f"{config} received {ids}")
                ages = run.vector(sink, "deliveryAge:vector")
                for (time, seq), (arrival, age) in zip(ids, ages, strict=True):
                    require(time == arrival and 0 < age < 5 and abs(time - age - (1 + 5 * (seq - 1))) < 1e-8,
                            f"{config} lost original sample time")
            controls = sum(run.scalar(node + ".app[0]", "controlSubmitted") for node in nodes)
            # Preamble + (96 PHY bits + 23 MAC, 20 IP, 8 UDP, 16 CARP bytes).
            control_airtime = controls * (0.01 + 79 * 8 / 19600)
            data = sum(run.scalar(node + ".app[0]", "dataSubmitted") for node in nodes)
            expected_airtime = control_airtime + data * (0.01 + 84 * 8 / 19600)
        else:
            count = 4
            expected_airtime = (12 if config.startswith("Flooding") else 8) * (0.01 + 98 * 8 / 19600)
        run.check(sink, "sinkUnique", count)
        energy = airtime = 0
        for node in nodes:
            power = run.vector(node + ".energyStorage", "powerConsumption:vector")
            energy += integrate(power, 21, float)
            radio = node + ".wlan[0].radio"
            if run.scalar(radio, "transmissionState:count") == 0:
                continue
            states = run.vector(radio, "transmissionState:vector")
            if states[0][0] > 0:
                states.insert(0, (0, 0))
            airtime += integrate(states, 21, lambda state: state == 2)
        require(abs(airtime - expected_airtime) < 1e-6, f"{config} airtime {airtime}, expected {expected_airtime}")
        require(energy > 4 * 21 * 0.1, f"{config} consumed less than the idle baseline")
        cost = f"{energy / count:.3f}" if count else "undefined"
        print(f"{config}: {count}/4 delivered, {airtime:.3f} s airtime ({control_airtime:.3f} s control), "
              f"{energy:.3f} J total, {cost} J/delivery", flush=True)


def iot(output, mode, senml):
    sink, sensor = "sink.app[0]", "sensor.app[0]"
    udp = simulate(output, mode, "Udp", ROOT / "showcases/maritimeiot/omnetpp.ini", 15)
    udp.check(sink, "unique", 3)
    udp.check(sensor, "generated", 3)
    udp.check(sensor, "suppressedByCap", 0)
    print("Udp: 3/3 ARDORA observations received without MIoT")
    integration = ROOT / "integrations/miot"
    subprocess.run([integration / "build"], env=dict(os.environ, MODE=mode), check=True)
    for config in ("ObserveFallback", "UnsupportedFormat"):
        run = simulate(output, mode, config, integration / "experiments.ini", 15, miot=True)
        rejected = config == "UnsupportedFormat"
        # Both outcomes are completed exchanges. Neither creates a subscription.
        run.check(sink, "requestCompleted:sum", 1)
        run.check(sink, "requestFailed:sum", 0)
        run.check(sink, "notificationReceived:sum", 0)
        run.check(sink, "activeObservations:last", 0)
        run.check(sink, "notAcceptable", int(rejected))
        run.check(sink, "waterTemperature:count", 0 if rejected else 1)
        run.check(sink, "encodedBytesReceived", 0 if rejected else 4)
        if rejected:
            print("UnsupportedFormat: 4.06 Not Acceptable, no reading")
        else:
            [(arrival, value)] = run.vector(sink, "waterTemperature:vector")
            require(value == 12 and 1 < arrival < 5 and run.vector(sink, "sampleAge:vector") == [(arrival, arrival)],
                    "Observe fallback lost the initial reading or its sample time")
            print("ObserveFallback: one reading, no subscription")
    for prefix in (["", "Senml"] if senml else [""]):
        delays = {}
        cases = ["Poll", "Observe", "Loss"]
        if prefix:
            cases.append("Delayed")
        for case in cases:
            config = prefix + case
            run = simulate(output, mode, config, integration / "experiments.ini", 15, miot=True)
            run.check(sink, "requestCompleted:sum", 5 if case == "Poll" else 1)
            run.check(sink, "requestFailed:sum", 0)
            run.check(sink, "notAcceptable", 0)
            run.check(sink, "notificationReceived:sum", 0 if case == "Poll" else 3)
            run.check(sensor, "retransmission:sum", int(case in ("Loss", "Delayed")))
            # A CBOR pack has 35 bytes at t=0 and 37 for the later 16-bit
            # timestamps. Poll reads samples zero and two twice each.
            first, later = (35, 37) if prefix else (4, 7)
            payload_bytes = 2 * first + 3 * later if case == "Poll" else first + 2 * later
            run.check(sink, "encodedBytesReceived", payload_bytes)
            values = run.vector(sink, "waterTemperature:vector")
            ages = run.vector(sink, "sampleAge:vector")
            require([value for _, value in values] == [12, 14, 13], f"{config} unexpected readings {values}")
            for (arrival, age), created in zip(ages, (0, 5, 9), strict=True):
                require(0.1 < age < 5 and abs(arrival - age - created) < 1e-8, f"{config} lost measurement time")
            delays[case] = ages[1][1]
            total = sum(run.scalar(node, "packetSent:sum(packetBytes)") for node in (sensor, sink))
            # The subscription or first poll has completed before the first
            # change. Each subsequent change reaches the buoy before the next.
            require(ages[0][0] < 5 and ages[1][0] < 9, f"{config} overlapping stale intervals")
            stale = ages[1][1] + ages[2][1]
            if case == "Loss":
                loss_stale, loss_bytes = stale, total
            elif case == "Delayed":
                require(total == loss_bytes and abs(stale - loss_stale - 1.5) < 1e-8,
                        "A delayed publication must preserve the sample time and wire cost")
            print(f"{config}: 3 fresh readings, {total:g} CoAP bytes ({total / 2:g} per change), "
                  f"14 C detected after {delays[case]:.3f} s, {stale:.3f} s stale", flush=True)
        require(delays["Observe"] < delays["Poll"] and delays["Loss"] - delays["Observe"] >= 2,
                f"Expected a visible retry penalty, observed {delays}")
    observe_recovery(output, mode, senml)


def observe_recovery(output, mode, senml):
    sink, sensor = "sink.app[0]", "sensor.app[0]"

    def run(config, horizon, starts, sends, failures, temperatures, rejected=0):
        result = simulate(output, mode, config, ROOT / "integrations/miot/experiments.ini", horizon, miot=True)
        requested = [t for t, _ in result.vector(sink, "requestStarted:vector")]
        packets = result.vector(sink, "packetSent:vector(packetBytes)")
        # Only the GETs exceed a four-byte empty ACK in these client traces.
        sent = [t for t, size in packets if size > 4]
        if config == "RefreshFailure":
            # MIoT jitters the refresh. Compare offsets from that request
            # while checking that it actually falls within the outage.
            require(len(requested) == 3 and 4.9 < requested[1] < 18 and sent[0] == requested[0] == 1,
                    f"Unexpected refresh requests {requested}, sent {sent}")
            refresh = requested[1]
            starts = [1] + [round(refresh + t, 9) for t in starts]
            sends = [1] + [round(refresh + t, 9) for t in sends]
        require(requested == starts and sent == sends, f"{config} started {requested}, sent {sent}")
        result.check(sink, "requestFailed:sum", failures)
        result.check(sink, "requestCompleted:sum", len(starts) - failures)
        result.check(sink, "retransmission:sum", failures)
        result.check(sink, "activeObservations:last", int(len(starts) > failures))
        result.check(sink, "notificationReceived:sum", len(temperatures) + rejected)
        result.check(sink, "waterTemperature:count", len(temperatures))
        result.check(sink, "rejectedSampleAge:count", rejected)
        if temperatures:
            readings = result.vector(sink, "waterTemperature:vector")
            ages = result.vector(sink, "sampleAge:vector")
            require([v for _, v in readings] == temperatures, f"{config} displayed {readings}")
            # Each value occurs just once in temperature.csv.
            for (arrival, value), (stamp, age) in zip(readings, ages, strict=True):
                created = {12: 0, 14: 5, 13: 9}[value]
                require(arrival == stamp and abs(arrival - age - created) < 1e-8,
                        f"{config} lost the time of the {value} C reading")
        total = sum(result.scalar(node, "packetSent:sum(packetBytes)") for node in (sensor, sink))
        print(f"{config}: GETs sent at {sent} s, {failures} failed, {temperatures} C accepted, "
              f"{rejected} stale, {total:g} CoAP bytes")
        return result

    for config in ("Blackout", "StopAtReconnect"):
        run(config, 15, [1], [1, 3], 1, [])
    run("PersistentBlackout", 18, [1, 8], [1, 3, 8, 10], 2, [])
    run("SecondChance", 18, [1, 9, 17], [1, 3, 9, 11, 17], 2, [13])
    # At the default 8 bps MIoT waits 19 s after the 19-byte GET times out at 7 s.
    run("PacedReconnect", 32, [1, 8], [1, 3, 26], 1, [13])

    for prefix in (["", "Senml"] if senml else [""]):
        recovered = run(prefix + "Reconnect", 15, [1, 8], [1, 3, 8], 1, [14, 13])
        filtered = run(prefix + "FreshOnly", 15, [1, 8], [1, 3, 8], 1, [13], 1)
        first, update = recovered.vector(sink, "sampleAge:vector")
        require(8 < first[0] < 9 and first[1] > 2 and update[1] < 2 and
                filtered.vector(sink, "rejectedSampleAge:vector") == [first] and
                filtered.vector(sink, "sampleAge:vector") == [update], f"{prefix} age filter changed the update")
        for result in (recovered, filtered):
            result.check(sink, "encodedBytesReceived", 74 if prefix else 14)
        for node in (sensor, sink):
            name = "packetSent:vector(packetBytes)"
            require(recovered.vector(node, name) == filtered.vector(node, name), "Filtering changed CoAP traffic")

    # Relative to the missed refresh, retry at +2 s, time out at +6 s
    # and submit a new registration at +7 s.
    result = run("RefreshFailure", 24, [0, 7], [0, 2, 7], 1, [12, 13])
    result.check(sensor, "retransmission:sum", 1)
    for node, name in ((sink, "activeObservations"), (sensor, "activeObservers")):
        changes = result.vector(node, name + ":vector")
        require([v for _, v in changes] == [1, 0, 1] and changes[0][0] < 4.9 < changes[1][0] < 18 < changes[2][0],
                f"{node} did not lose and restore its subscription: {changes}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--suite", choices=["carp", "miot", "all"], default="carp")
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    parser.add_argument("--text-only", action="store_true", help="For MIoT releases without the SenML codec")
    args = parser.parse_args()
    output = Path(tempfile.mkdtemp(prefix="ardora-acoustic-services-"))
    print(f"Results in {output}", flush=True)
    if args.suite in ("carp", "all"):
        carp(output, args.mode)
    if args.suite in ("miot", "all"):
        iot(output, args.mode, not args.text_only)


if __name__ == "__main__":
    main()
