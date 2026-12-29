"""Check the matched V55 runs and report service outcomes from opp_test stdout."""

import sys
from collections import defaultdict
from itertools import groupby
from math import ceil
from statistics import mean


SHARED = range(1, 5)  # 12.5, 6.25, 4.6875 and 3.125 W, in order
# Controls 1–4 share pair C, 5 forces pair A. Compare each guarded run
# with the fixed policy that should have identical on-air behavior.
GUARDED_CONTROLS = {6: 5, 7: 5, 8: 4}
POLICIES = 9
PROFILES = 6
SEEDS = 8
PROFILE_SIZE = SEEDS * POLICIES


def control_policy(policy):
    return GUARDED_CONTROLS.get(policy, policy)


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
    require(set(trials) == set(range(PROFILES * PROFILE_SIZE)), "Incomplete V55 trial matrix")
    return trials


def check_trial(number, trial, baseline):
    policy = control_policy(number % POLICIES)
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
            second = [(32 if policy == 5 else 30, start + 19.2)]
            require((data == first + second or (policy in SHARED and data == first)) and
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
    # Regression for the six fixed link budgets and seeded arrival intervals.
    # At 4 µW the two highest powers erase every overlap. At 4.6875 W
    # only packets acquired before the burst survive. At 3.125 W all survive
    # at 4 µW, but every overlap is lost at 3 and 2 µW.
    profile = number // PROFILE_SIZE
    expected_loss = set()
    if (policy in (1, 2) and profile == 3) or (policy in SHARED and profile in (4, 5)):
        expected_loss = overlaps
    elif (policy == 1 and profile in (0, 2)) or (policy == 3 and profile == 3):
        expected_loss = overlaps - leading
    require(lost == expected_loss,
            f"{number}: unexpected deliveries {sorted(expected_loss - lost)}, "
            f"unexpected losses {sorted(lost - expected_loss)}")
    streak = max((len(list(group)) for missing, group in groupby(i in lost for i in range(1, 25)) if missing), default=0)
    return lost, overlaps, leading, streak, delays


def compare(trials):
    print("profile policy delivered overlaps longest_loss mean_s p95_s bursts sat_mean_s sat_bit_s")
    for profile in range(PROFILES):
        start = PROFILE_SIZE * profile
        controls = range(start, start + PROFILE_SIZE, POLICIES)
        schedules = {tuple(trials[i]["tx"]) for i in controls}
        require(len(schedules) == SEEDS, "Access seeds did not produce eight different schedules")
        results = {}
        for i in controls:
            for policy in range(POLICIES):
                run = i + policy
                results[run] = check_trial(run, trials[run], trials[i]["tx"])
                if policy in GUARDED_CONTROLS:
                    control = trials[i + control_policy(policy)]
                    for kind in ("rx", "sat", "segment"):
                        require(trials[run][kind] == control[kind],
                                f"{run}: {kind} differs from fixed policy {control_policy(policy)}")
                if profile in (4, 5):
                    reference = trials[run - (profile - 3) * PROFILE_SIZE]
                    for kind in ("tx", "sat", "segment"):
                        require(trials[run][kind] == reference[kind],
                                f"{run}: {kind} differs from matched 4 µW trial")
            for policy in SHARED[1:]:
                run = i + policy
                require(trials[run]["sat"] == trials[run - 1]["sat"], f"{run}: satellite exposure changed with power")
                require(trials[run]["segment"] == trials[run - 1]["segment"],
                        f"{run}: satellite delivery timing changed with power")
                require(results[run][0] <= results[run - 1][0], f"{run}: lower power introduced a loss")
        for policy in range(POLICIES):
            runs = range(start + policy, start + PROFILE_SIZE, POLICIES)
            losses, overlaps, leading, streaks, delays = zip(*(results[i] for i in runs))
            require(policy == 0 or any(overlaps), f"{profile}/{policy}: no exposure to satellite data")
            if control_policy(policy) in SHARED:
                require(sum(map(len, overlaps)) == 16 and sum(map(len, leading)) == 4,
                        f"{profile}/{policy}: expected four messages starting before and twelve during a burst")
            latency = sorted(value for row in delays for value in row)
            sat = [time - (100 + period * 60) for i in runs for period, time in trials[i]["segment"]]
            bursts = sum(len(trials[i]["sat"]) for i in runs)
            if control_policy(policy) in SHARED:
                require(bursts == 28, f"{profile}/{policy}: expected four shared retries")
            # Fixed 180 s offered-load window per seed, starting at second 100.
            goodput = len(sat) * 900 * 8 / (SEEDS * 180)
            print(profile, policy, len(latency), sum(map(len, overlaps)), max(streaks),
                  round(mean(latency), 4), round(latency[ceil(.95 * len(latency)) - 1], 4),
                  bursts, round(mean(sat), 4) if sat else "-", goodput)


if __name__ == "__main__":
    compare(read_trials(sys.argv[1]))
