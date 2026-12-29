"""Replay a second pass over observed VDE arrivals. No decode decisions are inferred."""
from collections import defaultdict
from math import hypot, pi, isclose
from pathlib import Path
import argparse

import analyze

C = 299792458
FREQUENCY = 161837500
DURATION = 86112 / 36000


def arrival(t, receiver, offset, watts):
    y = 1010 + 4 * t if receiver == 0 else 20600 + 7 * t
    distance = hypot(975000, y - offset, 740000 - 300 * t)
    gain = 1.5 * (1 - (975000 / distance) ** 2)
    power = watts * gain * (C / (4 * pi * FREQUENCY * distance)) ** 2
    return t + distance / C, t + distance / C + DURATION, power


def peak(begin, end, bursts):
    # The sum changes only at an edge. A burst ending at an arrival is disjoint.
    starts = [max(begin, a) for a, b, _ in bursts if begin < b and a < end]
    return max((sum(p for a, b, p in bursts if a <= t < b) for t in starts), default=0)


def replay(trials):
    counts = defaultdict(int)
    # Retain exactly one fixed-policy copy per profile and seed. Reports have
    # no effect on this policy. The other reporting configurations are repeats.
    for index in range(1, 576, 16):
        trial = trials[index]
        analyze.evaluate(index, trial, trials[index - 1])
        for receiver in (0, 1):
            recorded = [(float(t), float(a), float(b), float(p)) for t, k, _, _, a, b, p in trial["burst"]
                        if int(k) == receiver]
            for t, a, b, p in recorded:
                left, right, power = arrival(t, receiver, 0, 3.125)
                analyze.require(abs(a-left) < 2e-12 and abs(b-right) < 2e-12 and isclose(p, power, rel_tol=1e-5),
                                "Unmatched native footprint")
            # A second track is displaced laterally by 100 km. Shift its
            # transmit times, then recompute both path length and gain.
            for name, shift, watts in (("single", None, 3.125), ("simultaneous", 0, 3.125),
                                       ("split", 0, 1.5625), ("staggered", 2.4, 3.125)):
                bursts = [arrival(t, receiver, 0, watts) for t, *_ in recorded]
                if shift is not None:
                    bursts.extend(arrival(t + shift, receiver, 100000, watts) for t, *_ in recorded)
                for _, k, _, a, b, _, desired in trial["tx"]:
                    if int(k) == receiver:
                        power = peak(float(a), float(b), bursts)
                        counts[name, receiver, "total"] += 1
                        counts[name, receiver, "overlap"] += power > 0
                        for db in (3, 6, 9):
                            counts[name, receiver, db] += power * 10 ** (db / 10) > float(desired)
    rows = []
    for name in ("single", "simultaneous", "split", "staggered"):
        for receiver in (0, 1):
            rows.append(dict(scenario=name, receiver=receiver+1, messages=counts[name, receiver, "total"],
                             overlaps=counts[name, receiver, "overlap"],
                             **{f"below_{db}dB": counts[name, receiver, db] for db in (3, 6, 9)}))
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    analyze.write_trials(replay(analyze.read(args.baseline)), args.output)
