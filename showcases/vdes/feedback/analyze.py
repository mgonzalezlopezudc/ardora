#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Validate native events and resample matched, independent access seeds."""

from collections import Counter, defaultdict
from math import hypot, isclose, log10, pi
import csv
import json
import os
from pathlib import Path
from statistics import fmean
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tests/maritime"))
from paired_campaign import paired_interval

POLICIES = ("exclusive", "fixed", "feedback", "predictive")
POWERS = (2.7e-6, 4.5e-6, 10e-6)
SEEDS = range(811, 823)
LINKS = ("both_ideal", "both_impaired", "one_ideal", "one_impaired")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read(path, count=576):
    trials = defaultdict(lambda: defaultdict(list))
    with open(path) as source:
        for line in source:
            if line.startswith("Feedback "):
                _, number, event, *values = line.split()
                trials[int(number)][event].append(tuple(values))
    require(set(trials) == set(range(count)), "Incomplete holdout")
    return trials


def decision_oracle(history, monitors, policy, now):
    """Rebuild the complete window independently of the MAC's bounded history."""
    if policy in POLICIES[:2]:
        return policy
    windows = []
    for radio in range(monitors):
        arrived = sorted((s, power, decoded) for arrival, s, power, decoded in history[radio] if arrival <= now)
        if not arrived:
            return "silent"
        fresh = [row for row in arrived if row[0] > now - 60]
        if not fresh:
            return "stale"
        for _, power, decoded in reversed(fresh):
            if decoded == "0":
                return "failed"
            if power < 120e-15:
                return "weak"
        windows.append(fresh)
    if policy == "feedback":
        return "strong"
    for fresh in windows:
        if len(fresh) < 2:
            return "insufficientHistory"
        (t0, p0, _), (t1, p1, _) = fresh[-2:]
        if p1 < p0 and p1 * (p1 / p0) ** ((now + 30 - t1) / (t1 - t0)) < 120e-15:
            return "forecastRisk"
    return "forecastClear"


def check_feedback(n, trial, radios, impaired, policy):
    reports = trial["report"]
    observations = {}
    finished = set()
    history = defaultdict(list)
    for t, radio, event, sample, watts, decoded in reports:
        t, radio, sample, watts = float(t), int(radio), float(sample), float(watts)
        key = (radio, sample)
        require(radio in radios and policy in POLICIES[2:], f"{n}: unexpected monitor")
        if event == "observed":
            require(t == sample and key not in observations, f"{n}: repeated observation")
            observations[key] = (watts, decoded)
            continue
        require(key in observations and key not in finished, f"{n}: report identity")
        finished.add(key)
        power, decoded_at_radio = observations[key]
        require(decoded == decoded_at_radio, f"{n}: changed decode outcome")
        if event == "lost":
            require(impaired and t == sample, f"{n}: invalid loss")
            continue
        if impaired:
            require(1 <= t - sample <= 24 and abs(10 * log10(watts / power)) <= 1.5001, f"{n}: impairment range")
        else:
            require(t == sample and power == watts, f"{n}: imperfect ideal feedback")
        late = any(s > sample for _, s, _, _ in history[radio])
        require(event == ("reordered" if late else "received"), f"{n}: delivery order")
        history[radio].append((t, sample, watts, decoded))
    require(set(observations) == finished, f"{n}: missing report disposition")
    if policy in POLICIES[2:]:
        expected = {(int(k), float(end)): float(power) for _, k, _, _, end, _, power in trial["tx"] if int(k) in radios}
        require({key: pair[0] for key, pair in observations.items()} == expected, f"{n}: observation coverage or power")
        delivered = {(int(k), float(receipt)) for _, k, _, receipt in trial["rx"]}
        require(all(decoded == str(int(key in delivered)) for key, (_, decoded) in observations.items()),
                f"{n}: decode differs from application receipt")
    for t, request, stage, reason, share, age, confidence in trial["decision"]:
        t = float(t)
        latest = [max((s for arrival, s, _, _ in history[k] if arrival <= t), default=None) for k in radios]
        oldest = -1 if None in latest else t - min(latest)
        score = 0 if oldest < 0 else max(0, 1 - oldest / 60)
        require(abs(oldest - float(age)) < 2e-12 and abs(score - float(confidence)) < 1e-6, f"{n}: feedback age")
        expected_reason = decision_oracle([history[k] for k in radios], len(radios), policy, t)
        expected_share = reason in ("fixed", "strong", "forecastClear")
        require(reason == expected_reason and share == str(int(expected_share)),
                f"{n}: {stage} at {t} expected {expected_reason}, got {reason}/{share}")
        if share == "1" and policy != "fixed":
            require(0 <= oldest < 60, f"{n}: stale authorization")
    return Counter(row[2] for row in reports)


def evaluate(n, trial, control, *, satellite_watts=3.125, second_only=False):
    policy = POLICIES[n % 4]
    seed, profile, link = 811 + n // 48, n // 16 % 3, n // 4 % 4
    monitors, impaired = 2 - link // 2, link % 2
    require(not second_only or monitors == 1, f"{n}: expected a single reporting link")
    radios = (1,) if second_only else tuple(range(monitors))
    require(trial["start"] == [("0", str(seed), policy, str(monitors), "0.2" if impaired else "0")],
            f"{n}: wrong configuration")
    require(trial["tx"] == control["tx"] and len(trial["tx"]) == 48, f"{n}: unmatched workload")
    arrivals, overlaps = {}, set()
    bursts = [tuple(map(float, row)) for row in trial["burst"]]
    require(bursts and [(r[0], r[2]) for r in bursts if r[1] == 0] ==
            [(r[0], r[2]) for r in bursts if r[1] == 1], f"{n}: unmatched burst recordings")
    grants = [(float(t), int(mode)) for t, mode in trial["grant"]]
    for t, k, mode, z, start, stop, interference in bursts:
        y = 1010 + 4 * t if k == 0 else 20600 + 7 * t
        distance = hypot(975000, y, 740000 - 300 * t)
        frequency, duration = {25: (161912500, 10046 / 4200), 28: (161837500, 86112 / 36000)}[mode]
        dipole_gain = 1.5 * (1 - (975000 / distance) ** 2)
        expected = satellite_watts * dipole_gain * (299792458 / (4 * pi * frequency * distance)) ** 2
        require(abs(z - (740000 - 300 * t)) < 1 and abs(start - t - distance / 299792458) < 2e-12
                and isclose(interference, expected, rel_tol=1e-5) and abs(stop - start - duration) < 2e-12,
                f"{n}: satellite path")
        require(any(g < t and band == mode and t - g < 20 for g, band in grants), f"{n}: missing allocation")
        if policy in POLICIES[:2]:
            require(mode == (25 if policy == "exclusive" else 28), f"{n}: wrong control band")
        elif mode == 28:
            require(any(float(row[0]) == t and row[2:4] in (("burst", "strong"), ("burst", "forecastClear"))
                        for row in trial["decision"]), f"{n}: shared burst without permission")
    for row in trial["tx"]:
        t, k, identity, begin, end, watts, received = map(float, row)
        distance = 1000 if k == 0 else 600 + 3 * t
        expected = watts * 1.5 * (299792458 / (4 * pi * 161837500 * distance)) ** 2
        require(watts == (8e-6 if k == 0 else POWERS[profile]) and isclose(received, expected, rel_tol=1e-5)
                and abs(begin - t - distance / 299792458) < 2e-12 and abs(end - begin - 1984 / 76800) < 2e-12,
                f"{n}: terrestrial path")
        arrivals[k, identity] = end
        if any(radio == k and mode == 28 and start < end and begin < stop
               for _, radio, mode, _, start, stop, _ in bursts):
            overlaps.add((k, identity))
    require(set(arrivals) == {(k, i) for k in range(2) for i in range(1, 25)}, f"{n}: message identities")
    rx = {(int(k), int(i)): float(t) for _, k, i, t in trial["rx"]}
    missing = set(arrivals) - set(rx)
    require(len(rx) == len(trial["rx"]) and all(arrivals[key] == t for key, t in rx.items())
            and missing <= overlaps, f"{n}: wrong delivery, timing or loss outside overlap")
    outcomes = trial["segment"] + trial["interrupt"] + trial["expired"]
    require(sorted(int(row[1]) for row in outcomes) == [1, 2, 3] and trial["end"] == [("330", str(len(trial["segment"])))],
            f"{n}: incomplete satellite outcomes")
    require([row[1] for row in trial["decision"] if row[2] == "submit"] == ["1", "2", "3"], f"{n}: missing decisions")
    if policy == "exclusive":
        require(not missing and len(trial["segment"]) == 3, f"{n}: reference degradation")
    for check, request, time in trial["expired"]:
        require(check == time, f"{n}: early expiry")
    for check, request, time in trial["interrupt"]:
        require(any(row[0] == time and row[1] == request and row[4] == "0" for row in trial["decision"]),
                f"{n}: interruption without corresponding veto")
    delays = []
    for check, request, confirmed, *receipt in outcomes:
        submitted = 40 + 60 * int(request)
        require(submitted < float(confirmed) <= float(check) == submitted + 60, f"{n}: outcome outside cycle")
        if receipt:
            require(submitted < float(receipt[0]) < float(confirmed), f"{n}: receipt time")
            arrival = float(receipt[0])
            require(any(submitted < t < arrival and abs(stop - arrival) < 1e-6
                        for t, k, _, _, _, stop, _ in bursts if k == 0), f"{n}: delivery without data burst")
            delays.append(arrival - submitted)
        else:
            delays.append(60)
    counts = check_feedback(n, trial, radios, impaired, policy)
    return dict(seed=seed, profile=profile, link=LINKS[link], policy=policy, missing=len(missing),
                unmonitored=sum(k not in radios for k, _ in missing), overlaps=len(overlaps), delay_s=fmean(delays),
                interrupted=len(trial["interrupt"]), expired=len(trial["expired"]),
                shared=sum(r[1] == 0 and r[2] == 28 for r in bursts),
                lost=counts["lost"], reordered=counts["reordered"], observed=counts["observed"])


def summarize(rows):
    expected = {(seed, profile, link, policy) for seed in SEEDS for profile in range(len(POWERS))
                for link in LINKS for policy in POLICIES}
    actual = {(r["seed"], r["profile"], r["link"], r["policy"]) for r in rows}
    require(len(rows) == len(expected) and actual == expected, "Missing or duplicate paired arm")
    results = {}
    for link in ("pooled", *LINKS):
        group = [row for row in rows if link == "pooled" or row["link"] == link]
        arms = {}
        for policy in POLICIES:
            arm = [row for row in group if row["policy"] == policy]
            by_seed = [[r for r in arm if r["seed"] == seed] for seed in SEEDS]
            delays = [fmean(r["delay_s"] for r in block) for block in by_seed]
            losses = [fmean(r["missing"] / 48 for r in block) for block in by_seed]
            if policy == "exclusive":
                reference = delays
            arm_result = {name: sum(row[name] for row in arm) for name in
                          ("missing", "unmonitored", "overlaps", "interrupted", "expired", "shared",
                           "observed", "lost", "reordered")}
            arms[policy] = dict(arm_result, runs=len(arm), loss=paired_interval(losses), delay_s=paired_interval(delays),
                                saved_s=paired_interval([a - b for a, b in zip(reference, delays)]))
        points = {p: (a["loss"]["mean"], a["delay_s"]["mean"]) for p, a in arms.items()}
        for p, (loss, delay) in points.items():
            arms[p]["frontier"] = not any(x <= loss and y <= delay and (x < loss or y < delay)
                                          for x, y in points.values())
        results[link] = arms
    return results


def analyze(path):
    trials = read(path)
    rows = [evaluate(n, trials[n], trials[n - n % 4]) for n in range(576)]
    for n in range(576):
        profile_start = n - n % 16
        require(trials[n]["tx"] == trials[profile_start]["tx"], f"{n}: changed access with feedback settings")
        if n % 4 < 2:
            require(all(
                trials[n][event] == trials[profile_start + n % 4][event] for event in ("grant", "burst", "rx", "segment", "expired")
            ), f"{n}: feedback channel affected control")
    for n in range(2, 576, 4):
        # The decode bit may depend on the selected band. Compare the exogenous
        # transport samples independently of that outcome.
        require([r[:-1] for r in trials[n]["report"]] == [r[:-1] for r in trials[n + 1]["report"]],
                f"{n}: unmatched report channel")
    reasons = {d[3] for trial in trials.values() for d in trial["decision"]}
    require({"forecastClear", "forecastRisk", "strong", "weak", "silent"} <= reasons, "Missing policy exposure")
    schedules = {tuple(trials[48 * seed]["tx"]) for seed in range(len(SEEDS))}
    require(len(schedules) == len(SEEDS), "Repeated access schedule")
    require(all(any(r[key] > 0 for r in rows) for key in ("missing", "unmonitored", "lost", "reordered", "interrupted")),
            "Missing challenge exposure")
    return rows, summarize(rows)


def write_frontier(results, output):
    fields = ("mean", "lower", "upper")
    metrics = ("loss", "delay_s", "saved_s")
    with output.open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["coverage", "policy", "frontier", "runs", "missing", "interruptions", "expired",
                         *(f"{m}_{f}" for m in metrics for f in fields)])
        for link, arms in results.items():
            for policy, arm in arms.items():
                writer.writerow([link, policy, int(arm["frontier"]), arm["runs"], arm["missing"],
                                 arm["interrupted"], arm["expired"],
                                 *(round(arm[m][f], 9) for m in metrics for f in fields)])


def write_trials(rows, output):
    with output.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    rows, results = analyze(sys.argv[1])
    if directory := os.environ.get("ARDORA_FEEDBACK_OUTPUT"):
        output = Path(directory)
        require(output.is_absolute(), "Use a fresh absolute output path")
        output.mkdir()
        with open(sys.argv[1]) as source, (output / "trace.events").open("x") as trace:
            trace.writelines(line for line in source if line.startswith("Feedback "))
        write_frontier(results, output / "frontier.csv")
        write_trials(rows, output / "trials.csv")
        (output / "runs.json").write_text(json.dumps(rows, indent=2) + "\n")
        (output / "summary.json").write_text(json.dumps(results, indent=2) + "\n")
    print(json.dumps(results, indent=2))
