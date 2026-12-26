"""Check the matched V55 runs and report service outcomes from opp_test stdout."""

import sys
from collections import defaultdict
from itertools import groupby
from math import ceil
from statistics import mean


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_trials(path):
    trials = defaultdict(lambda: defaultdict(list))
    with open(path) as log:
        for line in log:
            if line.startswith("V55 "):
                _, trial, kind, key, *values = line.split()
                trials[int(trial)][kind].append((int(key), *map(float, values)))
    require(set(trials) == set(range(128)), "Incomplete V55 trial matrix")
    return trials


def check_trial(number, trial, baseline):
    policy = number % 4
    tx, rx = trial["tx"], trial["rx"]
    bursts, segments = trial["sat"], trial["segment"]
    require(tx == baseline, f"{number}: terrestrial access changed between policies")
    require([row[0] for row in tx] == list(range(1, 25)), f"{number}: missing or repeated transmission")
    require(len(rx) == len(dict(rx)), f"{number}: duplicate delivery")
    received = dict(rx)
    require(received.keys() <= set(range(1, 25)), f"{number}: unknown delivery")
    # Each transfer starts at DC1. Pair A needs a second fragment.
    # A shared transfer may repeat its first burst if reception fails.
    if policy == 0:
        require(not bursts and not segments, f"{number}: satellite data in control")
    else:
        require([i for i, _ in segments] == [0, 1, 2], f"{number}: incomplete satellite delivery")
        for period, receipt in segments:
            start = 125.598 + 60 * period
            data = [(kind, time) for kind, time, _, _ in bursts if start - 1 < time < start + 59]
            first = [(30, start)]
            second = [(32 if policy == 3 else 30, start + 19.2)]
            require((data == first + second or (policy != 3 and data == first)) and
                    data[-1][1] + 2.39 < receipt < data[-1][1] + 2.40,
                    f"{number}: wrong satellite timing or fragment sequence")
        for _, time, begin, end in bursts:
            require(125 <= time < 280 and 0.0039 < begin - time < 0.0041 and 2.391 < end - begin < 2.393,
                    f"{number}: incorrect satellite arrival interval")
    overlaps = set()
    leading = set()
    delays = []
    for i, slot, begin, end in tx:
        # M.2092-2 Figure 28. Only default upper random access positions are enabled.
        require(slot % 90 in (18, 30, 42, 54, 66, 78), f"{number}: invalid upper RAC slot {slot}")
        submitted = 120 + 60 * ((i - 1) // 8) + 2 * ((i - 1) % 8)
        require(submitted < begin < end, f"{number}: invalid arrival interval")
        for _, _, first, stop in bursts:
            if begin < stop and first < end:
                overlaps.add(i)
                if begin < first:
                    leading.add(i)
        if i in received:
            require(received[i] == end, f"{number}: delivery time differs from RF arrival")
            delays.append(end - submitted)
    lost = set(range(1, 25)) - received.keys()
    # Regression for the four fixed link budgets and seeded arrival intervals.
    # At full power the two intermediate links retain a packet acquired
    # before the burst. At 4 µW even those packets fail at both shared powers.
    profile = number // 32
    expected_loss = set()
    if policy in (1, 2) and profile == 3:
        expected_loss = overlaps
    elif policy == 1 and profile in (0, 2):
        expected_loss = overlaps - leading
    require(lost == expected_loss,
            f"{number}: unexpected deliveries {sorted(expected_loss - lost)}, "
            f"unexpected losses {sorted(lost - expected_loss)}")
    streak = max((len(list(group)) for missing, group in groupby(i in lost for i in range(1, 25)) if missing), default=0)
    return lost, overlaps, leading, streak, delays


def compare(trials):
    print("profile policy delivered overlaps longest_loss mean_s p95_s bursts sat_mean_s sat_bit_s")
    for profile in range(4):
        start = 32 * profile
        schedules = {tuple(trials[i]["tx"]) for i in range(start, start + 32, 4)}
        require(len(schedules) == 8, "Access seeds did not produce eight different schedules")
        results = {i: check_trial(i, trials[i], trials[i - i % 4]["tx"]) for i in range(start, start + 32)}
        for i in range(start, start + 32, 4):
            require(trials[i + 1]["sat"] == trials[i + 2]["sat"], f"{i}: satellite exposure changed with power")
            require(results[i + 2][0] <= results[i + 1][0], f"{i}: lower power introduced a loss")
        for policy in range(4):
            runs = range(start + policy, start + 32, 4)
            losses, overlaps, leading, streaks, delays = zip(*(results[i] for i in runs))
            require(policy == 0 or any(overlaps), f"{profile}/{policy}: no exposure to satellite data")
            if policy in (1, 2):
                require(any(leading) and any(all_ids - early for all_ids, early in zip(overlaps, leading)),
                        f"{profile}/{policy}: missing traffic starting before or during a burst")
            latency = sorted(value for row in delays for value in row)
            sat = [time - (100 + period * 60) for i in runs for period, time in trials[i]["segment"]]
            bursts = sum(len(trials[i]["sat"]) for i in runs)
            # Fixed 180 s offered-load window per seed, starting at second 100.
            goodput = len(sat) * 900 * 8 / (8 * 180)
            print(profile, policy, len(latency), sum(map(len, overlaps)), max(streaks),
                  round(mean(latency), 4), round(latency[ceil(.95 * len(latency)) - 1], 4),
                  bursts, round(mean(sat), 4) if sat else "-", goodput)


if __name__ == "__main__":
    compare(read_trials(sys.argv[1]))
