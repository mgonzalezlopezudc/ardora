# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare on-air schedules, overlap losses and completion times for paired V55 trials."""

import os
import sys
from collections import defaultdict
from math import hypot, isclose, pi
from statistics import mean

TER_WATTS = (8e-6, 16e-6, 800e-6, 4e-6, 3e-6, 2e-6)
POLICIES = ("off", "ceiling", "exclusive", "adaptive", "challenge")
BURST_DURATION = {25: 10046 / 4200, 28: 86112 / 36000}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read_trials(path):
    trials = defaultdict(lambda: defaultdict(list))
    with open(path) as stream:
        for line in stream:
            if line.startswith("Coexist "):
                _, number, event, *values = line.split()
                trials[int(number)][event].append(tuple(map(float, values)))
    require(set(trials) == set(range(243)), "Incomplete adaptive trial matrix")
    return trials


def check_access(n, trial, baseline):
    profile, policy = (0, 4) if n >= 240 else (n // 40, n % 5)
    tx = trial["tx"]
    require([row[0] for row in tx] == list(range(1, 25)), f"{n}: missing or repeated transmission")
    require([row[:4] for row in tx] == [row[:4] for row in baseline["tx"]], f"{n}: changed access")
    distance = 10000 if profile == 2 else 1000
    gain = 1.5 * (299792458 / (4 * pi * 161837500 * distance)) ** 2
    for identity, slot, begin, end, watts, received in tx:
        require(slot % 90 in (18, 30, 42, 54, 66, 78) and
                abs(begin - slot * 60 / 2250 - distance / 299792458) < 2e-12 and
                abs(end - begin - 1984 / 76800) < 2e-12, f"{n}: invalid arrival {identity}")
        weakened = (policy == 4 and profile == 3 and begin < 130) or (n == 242 and 197 < begin < 199)
        power = 3e-6 if weakened else TER_WATTS[profile]
        require(watts == power and isclose(received, gain * watts, rel_tol=1e-4), f"{n}: wrong power {identity}")
    if policy == 4 and profile == 3:
        require(tx[0][-1] < 1.2e-13 and any(row[-1] > 1.2e-13 and row[3] < 160 for row in tx[1:]),
                f"{n}: no weak-to-strong transition")


def check_deliveries(n, trial):
    expected = {}
    overlaps, leading = set(), set()
    for identity, _, begin, end, _, received in trial["tx"]:
        for mode, _, _, start, stop in trial["sat"]:
            if mode == 28 and start < end and begin < stop:
                overlaps.add(identity)
                if begin < start:
                    leading.add(identity)
        # Regression against fixed pair C at 3.125 W. In the six V55
        # profiles only 3 and 2 microwatts at 1 km lost overlapping packets.
        if identity not in overlaps or received > 1e-13:
            expected[identity] = end
    require(trial["rx"] == list(expected.items()), f"{n}: wrong terrestrial deliveries or timing")
    return len(overlaps), len(leading)


def expected_modes(n, trial):
    if n == 240:
        return [25, 25, 25]
    if n in (4, 241, 242):
        return [25, 28, 25]
    profile, policy = n // 40, n % 5
    if policy == 1:
        return [28, 28, 28]
    if policy == 3 and profile < 4:
        return [25, 28, 28]
    if policy == 4 and profile == 3:
        return [25, 25, 28]
    if policy == 4 and profile >= 4:
        # A failed reception in period 1 must veto reuse at 220 s.
        delivered = dict(trial["rx"])
        return [25, 28, 25 if any(i not in delivered for i in range(9, 17)) else 28]
    return [25, 25, 25]


def check_bursts(n, trial, controls):
    bursts, grants = trial["sat"], trial["grant"]
    segments, interrupted = trial["segment"], trial["interrupt"]
    if n < 240 and n % 5 == 0:
        require(not bursts and not grants and not segments and not interrupted, f"{n}: data in off control")
        return 0
    require(sorted(key for key, _ in segments + interrupted) == [0, 1, 2], f"{n}: missing or duplicate outcome")
    # The terrestrial receiver sits 1,010 m off the satellite recipient's
    # perpendicular plane. The two propagation times differ by about 1.4 ns.
    for mode, _, time, begin, end in bursts:
        require(125 <= time < 280 and abs(begin - time - hypot(1200000, 1010) / 299792458) < 2e-12 and
                abs(end - begin - BURST_DURATION[mode]) < 2e-12,
                f"{n}: satellite arrival interval")
    expected_grants = []
    shared = 0
    for period, mode in enumerate(expected_modes(n, trial)):
        start = 125.598 + 60 * period
        data = [row for row in bursts if start - 1 < row[2] < start + 59]
        expected_grants.append((mode, 122.398 + 60 * period))
        if n in (4, 240, 241) and period == 1:
            # The last report in 240 expires at the ASC grant, one tick
            # earlier than in 241. Only a fresh report allows a shared grant.
            age_ps = 182398000000000 - round(trial["tx"][7][3] * 1e12)
            require(age_ps == 29092163331026 and trial["tx"][8][2] > start, f"{n}: report timing changed")
            if n != 240:
                require(not data and (period, start) in interrupted, f"{n}: stale report after allocation")
                continue
        control = controls[mode]
        reference = [row for row in control["sat"] if start - 1 < row[2] < start + 59]
        shared += mode == 28
        if n == 242 and period == 1:
            # The fixed control retries. This run withdraws permission after
            # the retry was scheduled and before its ASC opportunity.
            weak = trial["tx"][11]
            require(196.269 < weak[3] < 201.598 and weak[-1] < 1.2e-13 and
                    len(reference) == 2 and data == reference[:1] and (period, 201.598) in interrupted,
                    "242: stale retry was advertised or failed to interrupt at ASC")
            continue
        # The optimistic floor may admit a burst that needs a retry. Its
        # overlapping terrestrial reception failed, so that retry is vetoed.
        if n % 5 == 4 and n // 40 >= 4 and mode == 28 and len(reference) > 1:
            stop = dict(interrupted).get(period, 0)
            require(data == reference[:1] and start + 10 < stop < start + 11,
                    f"{n}: missing interruption before shared retry")
            continue
        if mode == 25 or len(data) == 2:
            expected_grants.append((mode, 141.598 + 60 * period))
        expected = [(mode, 30, start), (mode, 30 if mode == 28 else 32, start + 19.2)]
        receipt = dict(segments).get(period, 0)
        require(data and (mode == 28 or len(data) == 2) and [row[:3] for row in data] == expected[:len(data)] and
                abs(receipt - data[-1][2] - 1200000 / 299792458 - BURST_DURATION[mode]) < 2e-12,
                f"{n}: fragment sequence or time")
        require(data == reference and (period, receipt) in control["segment"],
                f"{n}: delivery or exposure differs from fixed mode {mode}")
    require(grants == expected_grants, f"{n}: wrong allocation schedule {grants}")
    return shared


def compare(trials):
    # Keep the three ASC boundary cases out of the matched policy averages.
    for n, baseline in ((240, 0), (241, 0), (242, 25)):
        trial = trials[n]
        check_access(n, trial, trials[baseline])
        check_deliveries(n, trial)
        check_bursts(n, trial, {28: trials[baseline + 1], 25: trials[baseline + 2]})
    print("profile policy deliveries overlaps leading shared_starts bursts delivered_sat interrupted mean_delivered_sat_s")
    for profile in range(6):
        group = range(profile * 40, (profile + 1) * 40, 5)
        schedules = {tuple(trials[i]["tx"]) for i in group}
        require(len(schedules) == 8, f"{profile}: repeated access schedule")
        for policy, name in enumerate(POLICIES):
            delivered = exposures = leading = shared = bursts = 0
            delays = []
            for i in group:
                n = i + policy
                trial = trials[n]
                check_access(n, trial, trials[i])
                overlaps, early = check_deliveries(n, trial)
                exposures += overlaps
                leading += early
                shared += check_bursts(n, trial, {28: trials[i + 1], 25: trials[i + 2]})
                delivered += len(trial["rx"])
                bursts += len(trial["sat"])
                delays.extend(receipt - 100 - 60 * period for period, receipt in trial["segment"])
            if policy == 1:
                require(exposures == 16 and leading == 4 and bursts == 28, f"{profile}: lost shared control exposure")
            if policy == 4 and profile >= 4:
                require(delivered < 192, f"{profile}: low floor did not expose a loss")
            print(profile, name, delivered, exposures, leading, shared, bursts, len(delays), 24 - len(delays) if policy else 0,
                  round(mean(delays), 6) if delays else "-")


if __name__ == "__main__":
    compare(read_trials(sys.argv[1]))
    # The native runner removes test.out after validation. Retain only the
    # measured events when a study requests an independently reusable trace.
    if path := os.environ.get("ARDORA_COEXISTENCE_TRACE"):
        with open(sys.argv[1]) as source, open(path, "x") as output:
            output.writelines(line for line in source if line.startswith("Coexist "))
