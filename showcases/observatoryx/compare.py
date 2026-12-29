# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare event outcomes on exactly matched IX and X deployment streams."""
from argparse import ArgumentParser
import csv
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from observatoryix import run as ix

MATCH = ("seed", "case", "calendar", "flags", "events", "offered", "denied", "failed",
         "dropped", "received", "radio_uJ", "sensing_uJ")


def event_history(row, rule):
    events = int(row["events"])
    delays = row[f"{rule}_delays"].split()
    if events != ix.DAYS or len(delays) != events:
        raise ValueError("Incomplete event history")
    hits = []
    for delay in delays:
        detected = delay != "-"
        if detected and not 0 < int(delay) <= 240:
            raise ValueError("Delay outside the scoring window")
        hits.append(detected)
    detected_count = sum(hits)
    unmatched = int(row[f"{rule}_unmatched"])
    if (detected_count != int(row[f"{rule}_hits"]) or unmatched < 0
            or int(row[f"{rule}_errors"]) != events - detected_count + unmatched):
        raise ValueError("Event history disagrees with score counters")
    return hits


def compare(prompt, variable):
    expected = [(str(seed), case.name) for seed in ix.SEEDS for case in ix.PANEL]
    if [(row["seed"], row["case"]) for row in prompt] != expected:
        raise ValueError("Missing or misordered reference deployments")
    cases = {}
    for before, after in zip(prompt, variable, strict=True):
        if any(before[key] != after[key] for key in MATCH):
            raise ValueError("Unpaired calendars, flags or transmission ledgers")
        cases.setdefault(before["case"], []).append((before, after))
    for case, pairs in cases.items():
        for rule in ix.decisions.RULES:
            lost = gained = 0
            for before, after in pairs:
                old, new = event_history(before, rule), event_history(after, rule)
                lost += sum(a and not b for a, b in zip(old, new, strict=True))
                gained += sum(not a and b for a, b in zip(old, new, strict=True))
            errors = f"{rule}_errors"
            delta = sum(int(b[errors]) - int(a[errors]) for a, b in pairs)
            counts = {key: sum(int(b[key]) for _, b in pairs)
                      for key in ("received", "age30", "age50", "overtaken")}
            yield dict(case=case, rule=rule, **counts, lost=lost, gained=gained,
                       mean_error_change=delta / len(pairs))


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prompt", type=Path)
    parser.add_argument("variable", type=Path)
    args = parser.parse_args()
    with args.prompt.open() as prompt, args.variable.open() as variable:
        rows = list(compare(list(csv.DictReader(prompt)), csv.DictReader(variable)))
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
