# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare VIII shore warning rules on paired synthetic sector deployments."""
import argparse
from collections import defaultdict
import csv
from dataclasses import dataclass
from hashlib import sha256
from itertools import product
import json
from math import ceil, sqrt
from pathlib import Path
import random
from statistics import mean, stdev
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from observatoryviii import decisions

DAYS = 30
FRAMES = 72
SEEDS = tuple(range(9001, 9041))
ATTEMPT_UJ = 1500
SAMPLE_UJ = 2100


@dataclass(frozen=True)
class Case:
    link: str
    bias: str
    capacity: int
    radio_uj: int
    patch: str = "mixed"

    @property
    def name(self):
        return f"{self.patch}-{self.link}-{self.bias}-{self.capacity}-{self.radio_uj}"


PRIMARY = Case("shared", "separated", 2, 9000)
PANEL = tuple(Case(*args) for args in product(
    ("independent", "shared"), ("separated", "persistent"), (64, 2), (9000, 3000)))
CONTROLS = (
    Case("open", "none", 64, 9000, "pair"),
    Case("open", "none", 64, 9000, "square"),
    Case("open", "none", 64, 9000, "quiet"),
    Case("open", "persistent", 64, 9000, "quiet"),
    Case("closed", "none", 64, 9000),
)


def digest(value):
    return sha256(json.dumps(value, separators=(",", ":")).encode()).hexdigest()


def generate(seed, case):
    rng = random.Random(seed)
    sizes = [2, 4] * (DAYS // 2)
    rng.shuffle(sizes)
    patches = {}
    high = set()
    for day, size in enumerate(sizes):
        onset = FRAMES * day + rng.randint(6, 59)
        site = 8 * rng.randrange(7) + rng.randrange(7)
        offset = FRAMES * day + rng.randint(6, 59)
        biased = 8 * rng.randrange(7) + rng.randrange(7)
        count = {"mixed": size, "pair": 2, "square": 4, "quiet": 0}[case.patch]
        if count:
            sites = (site, site + 1, site + 8, site + 9)[:count]
            patches[day] = (onset, sites)
            high.update(product(range(onset, onset + 3), sites))
        if case.bias != "none":
            gap = {"persistent": 1, "separated": 3}[case.bias]
            high.update(product((offset, offset + gap), (biased, biased + 1)))
    return patches, tuple(sorted(high))


def draw(seed, frame, stream, site=None):
    # Index by opportunity so a skipped attempt cannot move any later draw.
    return sha256(f"{seed}/{frame}/{stream}/{site}".encode()).digest()


def transmit(seed, case, high):
    spent = defaultdict(int)
    arrivals = defaultdict(list)
    denied = failed = dropped = 0
    for frame, site in high:
        key = (frame // FRAMES, site)
        if spent[key] + ATTEMPT_UJ > case.radio_uj:
            denied += 1
            continue
        spent[key] += ATTEMPT_UJ
        shared = case.link == "shared"
        if case.link == "closed" or (case.link != "open" and
                draw(seed, frame, "loss", None if shared else site)[0] < 64):
            failed += 1
            continue
        arrivals[frame].append(site)

    receipts = []
    for frame in sorted(arrivals):
        sites = sorted(arrivals[frame], key=lambda site: draw(seed, frame, "priority", site))
        dropped += max(0, len(sites) - case.capacity)
        receipts.extend((frame * 20 + 5, site, frame, 1) for site in sites[:case.capacity])
    attempts = failed + dropped + len(receipts)
    if (len(high) != denied + attempts or sum(spent.values()) != attempts * ATTEMPT_UJ
            or max(spent.values(), default=0) > case.radio_uj):
        raise ValueError("unbalanced record or energy ledger")
    ledger = dict(offered=len(high), denied=denied, failed=failed, dropped=dropped,
                  received=len(receipts), radio_uJ=sum(spent.values()),
                  sensing_uJ=SAMPLE_UJ * 64 * FRAMES * DAYS)
    return tuple(receipts), ledger


def score(patches, alarms):
    hits = {}
    unmatched = persistent = 0
    for minute, reason, members, route in alarms:
        persistent += reason == "persistent"
        day = minute // (FRAMES * 20)
        if day in patches and day not in hits:
            onset, sites = patches[day]
            delay = minute - onset * 20
            if (0 < delay <= 240 and
                    any(site in sites and onset <= frame < onset + 3 for site, frame in members)):
                hits[day] = delay
                continue
        unmatched += 1
    delays = sorted(hits.values())
    return dict(hits=len(hits), unmatched=unmatched, persistent=persistent,
                p95_min=delays[ceil(.95 * len(delays)) - 1] if delays else None,
                errors=len(patches) - len(hits) + unmatched), hits


def simulate(seed, case):
    patches, high = generate(seed, case)
    receipts, ledger = transmit(seed, case, high)
    row = dict(seed=seed, case=case.name, events=len(patches), calendar=digest(patches),
               flags=digest(high), receipts=digest(receipts), **ledger)
    delays = {}
    for rule in decisions.RULES:
        result, hits = score(patches, decisions.decide(receipts, rule))
        row.update({f"{rule}_{key}": value for key, value in result.items()})
        row[f"{rule}_delays"] = " ".join(str(hits.get(day, "-")) for day in patches)
        delays[rule] = hits
    return row, delays


def controls():
    expected = (
        ((30, 0), (0, 0), (30, 0)),
        ((30, 0), (30, 0), (30, 0)),
        ((0, 0), (0, 0), (0, 0)),
        ((0, 30), (0, 0), (0, 30)),
        ((0, 0), (0, 0), (0, 0)),
    )
    for case, outcomes in zip(CONTROLS, expected, strict=True):
        row, _ = simulate(899, case)
        actual = tuple((row[f"{rule}_hits"], row[f"{rule}_unmatched"])
                       for rule in decisions.RULES)
        if actual != outcomes:
            raise ValueError(f"{case.name} control failed: {actual}")
        yield row


def contrast(rows, fixed):
    differences = [row["adaptive_errors"] - row[f"{fixed}_errors"] for row in rows]
    center = mean(differences)
    half = 2.02269092003676 * stdev(differences) / sqrt(len(rows))
    return dict(mean=center, halfWidth=half or None, lower=center - half if half else None,
                upper=center + half if half else None)


def summarize(rows, delays):
    expected = [(seed, case.name) for seed in SEEDS for case in PANEL]
    if [(row["seed"], row["case"]) for row in rows] != expected:
        raise ValueError("incomplete or misordered panel")
    for seed in SEEDS:
        deployment = [row for row in rows if row["seed"] == seed]
        if len({row["calendar"] for row in deployment}) != 1:
            raise ValueError("unpaired calendar")
        for bias in ("separated", "persistent"):
            if len({row["flags"] for row in deployment if bias in row["case"]}) != 1:
                raise ValueError("unpaired high flags")
    summary = {}
    for case in PANEL:
        group = [row for row in rows if row["case"] == case.name]
        events = sum(row["events"] for row in group)
        totals = dict(events=events)
        for rule in decisions.RULES:
            counts = {key: sum(row[f"{rule}_{key}"] for row in group)
                      for key in ("hits", "unmatched", "persistent", "errors")}
            lags = sorted(lag for seed in SEEDS
                          for lag in delays[seed, case.name][rule].values())
            if events != DAYS * len(SEEDS) or len(lags) != counts["hits"]:
                raise ValueError("incomplete scores")
            totals[rule] = dict(**counts, recall=counts["hits"] / events,
                                p95_min=lags[ceil(.95 * len(lags)) - 1] if lags else None)
        if case == PRIMARY:
            intervals = {fixed: contrast(group, fixed) for fixed in ("pair", "triple")}
            totals["adaptiveMinusFixed"] = intervals
            totals["passes"] = all(item["upper"] is not None and item["upper"] < -1
                                   for item in intervals.values())
        summary[case.name] = totals
    return summary


def write_csv(path, rows):
    with path.open("x", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def campaign(out, holdout):
    out.mkdir(parents=True)
    write_csv(out / "controls.csv", list(controls()))
    rows, delays = [], {}
    for seed in SEEDS if holdout else (899,):
        for case in PANEL:
            row, delays[seed, case.name] = simulate(seed, case)
            rows.append(row)
    write_csv(out / "pairs.csv", rows)
    if holdout:
        summary = summarize(rows, delays)
        (out / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    sources = (Path(__file__).resolve(), Path(decisions.__file__).resolve())
    manifest = dict(python=sys.version.split()[0], days=DAYS, primary=PRIMARY.name,
                    sources={str(path.relative_to(HERE.parent)): sha256(path.read_bytes()).hexdigest()
                             for path in sources},
                    results={path.name: sha256(path.read_bytes()).hexdigest()
                             for path in sorted(out.iterdir())})
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--holdout", action="store_true")
    args = parser.parse_args()
    campaign(args.out, args.holdout)
