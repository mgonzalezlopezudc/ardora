# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check the ten native JANUS runs against propagation and RNG replay."""

import argparse
import json
from math import isclose, log10
from pathlib import Path
import shlex
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
from showcases.acousticsensitivity.channel import FRAME_S, receive
from evidence import validate_campaign

LOW_POWER = {"BelowSensitivity", "LowerThreshold"}
CASES = {"Near", "Direct", "Far", "Echo", "Weak", "Overlap", "Moving", "Doppler"} | LOW_POWER
NS = 10**9
TX = [2_200_000_000 + i * 6 * NS for i in range(100)]


def require(ok, message):
    if not ok:
        raise ValueError(message)


def overlap_noise(weak=False):
    """Effective noise for 0.4 s alone followed by 0.7 s of interference."""
    other = receive(1600, 0, tx_dbm=-120 if weak else -30)
    ratio = 10 ** (other.snir_db / 10)
    fraction = (0.4 + (FRAME_S - 0.4) / (1 + ratio)) / FRAME_S
    return -84 - 10 * log10(fraction)


def predict(case, start_ns):
    distance = {"Near": 500, "Far": 1500}.get(case, 1000)
    if case in ("Moving", "Doppler"):
        distance = 1400 - 1.5 * start_ns / NS
    noise = overlap_noise(case == "Weak") if case in ("Weak", "Overlap") else -84
    return receive(distance, 0, noise_dbm=noise,
                   tx_dbm=-60 if case in LOW_POWER else -30,
                   radial_mps=1.5 if case == "Doppler" else 0,
                   surface_power=0.5 if case == "Echo" else 0)


def read_vectors(lines):
    """Keep declarations for recorded series even when no samples were emitted."""
    ids, samples = {}, {}
    for line in lines:
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector":
            _, index, module, signal, layout = fields
            key = module.removeprefix("JanusLink."), signal.removesuffix(":vector")
            require(layout == "ETV" and index not in ids and key not in samples, "ambiguous vector")
            ids[index] = key
            samples[key] = []
        elif fields[0].isdigit():
            index, _, time, value = fields
            require(index in ids, "undeclared vector")
            samples[ids[index]].append((round(float(time) * NS), float(value)))
    return samples


def check_run(directory, case):
    vec, = directory.glob("*.vec")
    sca, = directory.glob("*.sca")
    scalar_lines = sca.read_text().splitlines()
    with vec.open() as stream:
        next(stream)
        run_id = next(stream).strip()
        samples = read_vectors(stream)
    require(run_id.startswith(f"run {case}-0-") and scalar_lines[1] == run_id, "run ID")
    values = {}
    for line in scalar_lines:
        if line.startswith("scalar JanusLink.destination."):
            _, module, key, value = shlex.split(line)
            values[module.removeprefix("JanusLink.destination."), key] = float(value)

    def series(module, name):
        require((module, name) in samples, f"{case} missing {module}.{name}")
        return samples[module, name]

    def changes(module, signal, state):
        return [t for t, s in series(module, signal) if s == state]

    for sender in (["source", "other"] if case in ("Weak", "Overlap") else ["source"]):
        require(changes(sender + ".radio", "transmissionState", 2) == TX, "TX start")
        require(changes(sender + ".radio", "transmissionState", 0)
                == [t + round(FRAME_S * NS) for t in TX], "TX end")
        powers = [p for _, p in series(sender + ".mac", "channelPower")]
        require(len(powers) == 2200 and all(isclose(p, 10 ** (-114 / 10)) for p in powers),
                "background power at sensing windows")
    start, end, ratios, per, decoded = [], [], [], [], []
    # In a serial run seed-set 0 maps RNG 1 to MT19937 seed 1. Each
    # interior decision consumes one 32-bit word, endpoints consume none.
    draws = iter(np.random.RandomState(1).randint(2**32, size=len(TX), dtype=np.uint32))
    for t in TX:
        rx = predict(case, t)
        if rx.power_dbm < (-110 if case == "LowerThreshold" else -90):
            continue
        start.append(t + round(rx.delay_s * NS))
        end.append(t + round((rx.delay_s + rx.spread_s + FRAME_S) * NS))
        ratios.append(10 ** (rx.snir_db / 10))
        # Evaluate the table after the case-specific gate. The service API
        # includes a fixed -90 dBm gate, which the low-threshold control changes.
        p = min(1., max(0., (10 - rx.snir_db) / 5))
        per.append(p)
        decoded.append(int(p == 0 or (p < 1 and int(next(draws)) / 2**32 >= p)))
    observed_start = changes("destination.radio", "receptionState", 3)
    require(observed_start == start, f"{case} arrival starts")
    if case == "BelowSensitivity":
        require(series("destination.radio", "receptionState") == [(0, 1.)], "expected idle receiver")
    # The 1 fW competitor alters mean SNIR by only 7.95e-9 and PER by
    # 1.24e-9. Resolve both shifts on every packet. The echo calculation
    # separately needs tolerance for nanosecond rounding of the delay.
    tolerance = 1e-12 if case in ("Direct", "Weak") else 1e-8
    for module, name, expected in (("measurement", "meanSnir", ratios),
                                   ("destination.radio", "packetErrorRate", per),
                                   ("measurement", "decoded", decoded)):
        observed = series(module, name)
        require([t for t, _ in observed] == end and
                all(isclose(x, y, rel_tol=tolerance, abs_tol=tolerance)
                    for x, (_, y) in zip(expected, observed, strict=True)),
                f"{case} {name} or completion time")
    count = len(per)
    failed = count - sum(decoded)
    for module, key, expected in (("radio.receiver", "PER attempts", count),
                                  ("radio.receiver", "PER failures", failed),
                                  ("radio.receiver", "PER outside table range", 0),
                                  ("mac", "packetDropped:count", failed),
                                  ("app", "baselineReceived:count", sum(decoded))):
        require(values[module, key] == expected, f"{case} {key}")
    snir = series("measurement", "meanSnir")
    errors = series("destination.radio", "packetErrorRate")
    return dict(wanted_sends=len(TX), attempts=len(errors),
                failures=int(values["radio.receiver", "PER failures"]),
                replayed_draws=sum(0 < p < 1 for _, p in errors),
                delivered=int(values["app", "baselineReceived:count"]),
                first_arrival_ns=observed_start[0] if observed_start else None,
                first_completion_ns=snir[0][0] if snir else None,
                first_mean_snir=round(snir[0][1], 12) if snir else None,
                first_per=round(errors[0][1], 12) if errors else None)


def check(directory, mode):
    rows = validate_campaign(directory, mode)
    require(len(rows) == len(CASES) and {r["config"] for r in rows} == CASES, "case inventory")
    for row in rows:
        meta = row["metadata"]
        require(row["ini"] == "showcases/acousticsensitivity/omnetpp.ini" and
                row["run"] == meta["seed"] == 0 and float(meta["horizon_s"]) == 600, "design")
    configs = {row["config"]: row["metadata"]["effective_config"] for row in rows}
    baseline = configs["BelowSensitivity"]
    require(baseline["*.source.radio.transmitter.analogModel.power"] == "1nW" and
            baseline["**.radio.receiver.analogModel.defaultSensitivity"] == "-90dBm" and
            configs["LowerThreshold"] == {**baseline, "extends": "BelowSensitivity",
                "*.destination.radio.receiver.analogModel.defaultSensitivity": "-110dBm"},
            "unmatched sensitivity controls")
    results = {r["config"]: check_run(directory / r["directory"], r["config"]) for r in rows}
    direct, weak = results["Direct"], results["Weak"]
    reference, interfered = predict("Direct", TX[0]), predict("Weak", TX[0])
    require(isclose(direct["first_mean_snir"] - weak["first_mean_snir"],
                    10 ** (reference.snir_db / 10) - 10 ** (interfered.snir_db / 10), abs_tol=2e-12)
            and isclose(weak["first_per"] - direct["first_per"],
                        interfered.per - reference.per, abs_tol=2e-12),
            "unresolved weak interference")
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), required=True)
    args = parser.parse_args()
    print(json.dumps(check(args.directory, args.mode), sort_keys=True, indent=2))
