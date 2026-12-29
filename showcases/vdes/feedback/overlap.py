"""Verify native co-channel arrivals and choose a policy on separate access seeds."""
import argparse
from collections import defaultdict
from math import hypot, isclose, pi
from pathlib import Path
from statistics import fmean

from analyze import POWERS, check_feedback, read, require, write_trials

ARMS = ("single", "double", "exclusive", "split", "first", "second", "first_half", "second_half")
C = 299792458


def evaluate(n, trial, baseline):
    seed, profile, arm = 811 + n // 24, n // 8 % 3, n % 8
    stations = 1 if arm == 0 else 2
    watts = 1.5625 if arm in (3, 6, 7) else 3.125
    policy = "predictive" if arm >= 4 else "exclusive" if arm == 2 else "fixed"
    require(trial["start"] == [("0", str(seed), policy, "1", "0")] and
            trial["arm"] == [("0", str(arm))] and trial["end"] == [("330", str(stations))],
            f"{n}: run identity or horizon")
    require(trial["tx"] == baseline["tx"] and len(trial["tx"]) == 48, f"{n}: unmatched workload")
    check_feedback(n, trial, (0 if arm in (4, 6) else 1,), False, policy)
    require([row[1] for row in trial["decision"] if row[2] == "submit"] == ["1", "2", "3"],
            f"{n}: missing policy decisions")

    # Each mirrored transmitter must illuminate both terrestrial radios
    # at the same time. Rebuild the paths from the initial ECEF coordinates.
    paths = defaultdict(set)
    intervals = defaultdict(list)
    joules = 0
    for row in trial["air"]:
        t, i, k, mode, z, start, stop, power, received = map(float, row)
        require(i in range(stations) and k in (0, 1) and mode in (25, 28), f"{n}: unexpected path")
        y = 1010 + 4 * t if k == 0 else 20600 + 7 * t
        height = 740000 - 300 * t
        distance = hypot(975000, y, height)
        frequency, duration = (161837500, 86112 / 36000) if mode == 28 else (161912500, 10046 / 4200)
        expected = watts * 1.5 * (1 - (975000 / distance)**2) * (C / (4 * pi * frequency * distance))**2
        require(power == watts and abs(z - (1 - 2 * i) * height) < 1 and
                abs(start - t - distance / C) < 2e-12 and abs(stop - start - duration) < 2e-12 and
                isclose(received, expected, rel_tol=1e-5), f"{n}: wrong path or power")
        require((i, k) not in paths[t, mode], f"{n}: duplicate burst")
        paths[t, mode].add((i, k))
        if k == 0:
            joules += power * duration
        if mode == 28:
            require(policy != "exclusive" and any(float(d[0]) == t and d[2] == "burst" and d[4] == "1"
                                                  for d in trial["decision"]), f"{n}: unauthorized sharing")
            intervals[k].append((start, stop))
        else:
            require(policy != "fixed", f"{n}: fixed sharing changed band")
    require(paths and all(len(group) == 2 * stations for group in paths.values()), f"{n}: incomplete overlap")
    if arm == 1:
        require([row for row in trial["air"] if row[1] == "0"] == baseline["air"], f"{n}: primary path changed")

    sent = {}
    exposed = set()
    for row in trial["tx"]:
        t, k, identity, start, stop, power, received = map(float, row)
        distance = 1000 if k == 0 else 600 + 3 * t
        require(power == (8e-6 if k == 0 else POWERS[profile]) and
                abs(start - t - distance / C) < 2e-12 and abs(stop - start - 1984 / 76800) < 2e-12 and
                isclose(received, power * 1.5 * (C / (4 * pi * 161837500 * distance))**2, rel_tol=1e-5),
                f"{n}: terrestrial path changed")
        sent[k, identity] = stop
        if any(a < stop and start < b for a, b in intervals[k]):
            exposed.add((k, identity))
    rx = {(int(k), int(j)): float(t) for _, k, j, t in trial["rx"]}
    missing = sent.keys() - rx.keys()
    require(set(sent) == {(k, j) for k in range(2) for j in range(1, 25)} and
            len(rx) == len(trial["rx"]) and all(sent.get(key) == t for key, t in rx.items()) and
            missing <= exposed, f"{n}: receipt or unexplained loss")
    delays = {}
    confirmed = set()
    for check, i, j, success, time in trial["outcome"]:
        submitted = 40 + 60 * int(j)
        require(success in ("0", "1") and submitted < float(time) <= float(check) == submitted + 60,
                f"{n}: outcome outside cycle")
        delays[i, j] = float(time) - submitted if success == "1" else 60
        if success == "1":
            confirmed.add((i, j))
    deliveries = [(i, j) for _, i, j in trial["delivery"]]
    require(len(delays) == len(trial["outcome"]) and
            set(delays) == {(str(i), str(j)) for i in range(stations) for j in range(1, 4)} and
            sorted(confirmed) == sorted(deliveries), f"{n}: unmatched satellite result")
    losses = [sum(link == k for link, _ in missing) for k in range(2)]
    return dict(seed=seed, profile_uW=POWERS[profile] * 1e6, arm=ARMS[arm], watts=watts,
                exposed=len(exposed), loss_first=losses[0], loss_second=losses[1],
                requests=len(delays), confirmed=len(confirmed), charged_s=round(fmean(delays.values()), 6),
                data_rf_j=round(joules, 6))


def metrics(rows):
    a = 24 * len(rows) - sum(r["loss_first"] for r in rows)
    b = 24 * len(rows) - sum(r["loss_second"] for r in rows)
    return dict(passes=len(rows), lost=48 * len(rows) - a - b, terrestrial=48 * len(rows),
                jain=round((a + b)**2 / (2 * (a*a + b*b)), 7) if a + b else None,
                confirmed=sum(r["confirmed"] for r in rows), requests=sum(r["requests"] for r in rows),
                charged_s=round(fmean(r["charged_s"] for r in rows), 6),
                data_rf_j=round(fmean(r["data_rf_j"] for r in rows), 6))


def compare(rows):
    summary = [dict(arm=arm, **metrics([r for r in rows if r["arm"] == arm and r["seed"] >= 817])) for arm in ARMS]
    selections, chosen = [], []
    for profile in sorted({r["profile_uW"] for r in rows}):
        arms = {arm: [r for r in rows if r["profile_uW"] == profile and r["arm"] == arm] for arm in ARMS[4:]}

        def rank(arm):
            fit = metrics([r for r in arms[arm] if r["seed"] < 817])
            return fit["lost"], -fit["confirmed"], fit["charged_s"], fit["data_rf_j"], arm

        winner = min(arms, key=rank)
        test = [r for r in arms[winner] if r["seed"] >= 817]
        chosen.extend(test)
        selections.append(dict(profile_uW=profile, arm=winner, **metrics(test)))
    summary.append(dict(arm="selected", **metrics(chosen)))
    return summary, selections


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    trials = read(args.trace, 288)
    rows = [evaluate(n, trials[n], trials[n - n % 8]) for n in range(288)]
    summary, selections = compare(rows)
    args.output.mkdir(parents=True, exist_ok=True)
    for name, records in (("passes", rows), ("holdout", summary), ("selected", selections)):
        write_trials(records, args.output / (name + ".csv"))
