"""Compare complete matched passes. Choose settings on separate access seeds."""
import argparse
from collections import defaultdict
import csv
from pathlib import Path
from statistics import fmean

import analyze
from analyze import require
from placement import ARMS

# Use six access seeds for design and the remaining six for evaluation.
SPLIT = 817
POWERS = (3.125, 1.5625)
REPORTERS = ("both", "first", "second")


def reference_number(index, second):
    # The second-only sweep omits the two both-monitor blocks in each profile.
    return (index // 8) * 16 + 8 + index % 8 if second else index


def collect(base, directory):
    control = analyze.read(base)
    rows = []
    for arm, (watts, second) in {"base": (3.125, False), **ARMS}.items():
        trials = control if arm == "base" else analyze.read(directory / arm / "trace.events", 288 if second else 576)
        for i in range(len(trials)):
            n = reference_number(i, second)
            trial = trials[i]
            row = analyze.evaluate(n, trial, control[n - n % 16], satellite_watts=watts, second_only=second)
            if i % 4 == 3:
                require([r[:-1] for r in trials[i-1]["report"]] == [r[:-1] for r in trial["report"]],
                        f"{arm}/{i}: different report channels")
            if i % 4 < 2:
                origin = trials[i - i % (8 if second else 16) + i % 4]
                require(all(trial[event] == origin[event] for event in ("grant", "burst", "rx", "segment", "expired")),
                        f"{arm}/{i}: control changed with feedback")
            coverage, channel = row.pop("link").split("_")
            rows.append(dict(watts=watts, reporters="second" if second else "first" if coverage == "one" else "both",
                             channel=channel, **row))
    return rows


def check_threshold(directory):
    reference = analyze.read(directory / "half/trace.events")
    relaxed = analyze.read(directory / "threshold/trace.events", 4)
    for i in range(4):
        if i != 1:
            require(relaxed[i] == reference[i], f"{i}: nonsharing control changed with threshold")
        row = analyze.evaluate(i, relaxed[i], reference[i], satellite_watts=1.5625)
        if i == 1:
            require(len(reference[i]["expired"]) == 3 and len(relaxed[i]["segment"]) == 3
                    and relaxed[i]["burst"][:2] == reference[i]["burst"][:2] and row["shared"] == 3,
                    "Expected the same first shared burst and recovery of all three requests")


def metrics(rows):
    return dict(trials=len(rows), missing=sum(r["missing"] for r in rows),
                unmonitored=sum(r["unmonitored"] for r in rows),
                interrupted=sum(r["interrupted"] for r in rows), expired=sum(r["expired"] for r in rows),
                delay_s=round(fmean(r["delay_s"] for r in rows), 6))


def choose(arms, budget):
    # Compare one setting per pass, before slot selection. Every failure costs 60 s.
    options = []
    for (watts, policy), rows in arms.items():
        fit = [r for r in rows if r["seed"] < SPLIT]
        if sum(r["missing"] for r in fit) <= budget:
            options.append((fmean(r["delay_s"] for r in fit), watts, policy))
    return min(options)[1:]


def summarize(rows):
    groups = defaultdict(lambda: defaultdict(list))
    for r in rows:
        key = r["reporters"], r["channel"], r["profile"]
        groups[key][r["watts"], r["policy"]].append(r)
    expected = {(m, c, p) for m in REPORTERS for c in ("ideal", "impaired") for p in range(3)}
    require(set(groups) == expected, "Missing or unexpected deployment")
    choices, selected = [], defaultdict(list)
    for (m, c, profile), arms in sorted(groups.items()):
        require(set(arms) == {(w, p) for w in POWERS for p in analyze.POLICIES}, "Missing setting")
        for setting, block in arms.items():
            require(sorted(r["seed"] for r in block) == list(analyze.SEEDS), "Unpaired access seeds")
            selected[m, str(setting[0]), setting[1]].extend(r for r in block if r["seed"] >= SPLIT)
        for budget in (0, 3):
            watts, policy = choose(arms, budget)
            holdout = [r for r in arms[watts, policy] if r["seed"] >= SPLIT]
            choices.append(dict(reporters=m, channel=c, profile=profile, budget=budget,
                                watts=watts, policy=policy, **metrics(holdout)))
            selected[m, "selected", f"budget-{budget}"].extend(holdout)
    summary = [dict(reporters=m, watts=w, policy=p, **metrics(block))
               for (m, w, p), block in sorted(selected.items())]
    return choices, summary


def load(path):
    with path.open() as stream:
        return [{k: v if k in ("reporters", "channel", "policy") else float(v)
                 if k in ("watts", "delay_s") else int(v) for k, v in row.items()} for row in csv.DictReader(stream)]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path, help="original trace.events")
    parser.add_argument("directory", type=Path, help="parent of far, half, half_far and threshold")
    args = parser.parse_args()
    check_threshold(args.directory)
    trials = collect(args.baseline, args.directory)
    choices, summary = summarize(trials)
    for name, records in (("passes", trials), ("choices", choices), ("summary", summary)):
        analyze.write_trials(records, args.directory / (name + ".csv"))
