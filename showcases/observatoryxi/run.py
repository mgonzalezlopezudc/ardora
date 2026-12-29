# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare packet and detection policies on the Observatory IX calendars."""
import argparse
from collections import defaultdict
import csv
from dataclasses import asdict
import hashlib
import json
from math import ceil
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "tests/maritime")]
from examples.maritimegateway.scripts import observation_freshness
from paired_campaign import campaign, paired_interval
from showcases.acousticsensitivity import channel
from showcases.observatoryxi import model
from showcases.observatoryxi.model import Policy, decisions, ix

BUDGET = 8 * model.FORWARD_UJ
POLICIES = {
    "original": Policy(),
    "oldest": Policy(oldest_first=True),
    "deadline": Policy(deadline=True),
    "retry": Policy(retry=True),
    "limited": Policy(relay_daily_uj=BUDGET),
    "limited-deadline": Policy(deadline=True, relay_daily_uj=BUDGET),
    "combined": Policy(oldest_first=True, deadline=True, retry=True, relay_daily_uj=BUDGET),
}
CHANNEL_POLICIES = ("original", "retry")
ARCHIVE = ROOT / "audit/ocean"


def references(phase):
    paths = dict(prompt=ARCHIVE / f"ix/{phase}/pairs.csv")
    if phase == "holdout":
        paths["variable"] = ARCHIVE / "x/variable.csv"
    return paths


def baseline(seed, case, patches, flags, receipts, ledger, reference):
    """Match every column, including the three complete 30-day score histories."""
    row = dict(seed=seed, case=case.name, events=len(patches), calendar=ix.digest(patches),
               flags=ix.digest(flags), receipts=ix.digest(receipts))
    for key in ("offered", "denied", "failed", "dropped", "received", "radio_uJ", "sensing_uJ"):
        row[key] = ledger[key]
    for rule in decisions.RULES:
        score, hits = ix.score(patches, model.detect(receipts, rule))
        row.update({f"{rule}_{k}": value for k, value in score.items()})
        row[f"{rule}_delays"] = " ".join(str(hits.get(d, "-")) for d in patches)
    if "age30" in reference:
        ages = [t - model.FRAME * f for t, _, f, _ in receipts]
        latest = [-1] * 64
        overtaken = 0
        for _, site, frame, _ in receipts:
            overtaken += frame < latest[site]
            latest[site] = max(frame, latest[site])
        row.update(age30=ages.count(30), age50=ages.count(50), overtaken=overtaken)
    if {k: "" if v is None else str(v) for k, v in row.items()} != reference:
        raise ValueError(f"{seed} {case.name} differs from archived scores or packet stream")


def age(receipts):
    per_site = defaultdict(list)
    for minute, site, frame, _ in receipts:
        per_site[site].append((minute * 60, frame * model.FRAME * 60))
    area = duration = 0
    for events in per_site.values():
        result = observation_freshness.freshness(events, 0, model.HORIZON * 60)
        area += result["areaSecondsSquared"] or 0
        duration += result["definedSeconds"]
    return dict(area_min2=area / 3600, defined_min=int(duration) // 60,
                late=sum(t - model.FRAME * f > model.DEADLINE for t, _, f, _ in receipts))


def evaluate(seed, case, patches, flags, refs, mode=None):
    rows = {}
    if mode is None:
        receipts, ledger = model.transport(seed, case, flags, hold=lambda frame: 0)
        baseline(seed, case, patches, flags, receipts, ledger, refs["prompt"][seed, case.name])
    link = channel.Channel(seed, mode) if mode else None
    for name in CHANNEL_POLICIES if mode else POLICIES:
        receipts, ledger = model.transport(seed, case, flags, POLICIES[name], link=link)
        if mode is None and name == "original" and "variable" in refs:
            baseline(seed, case, patches, flags, receipts, ledger, refs["variable"][seed, case.name])
        metrics = age(receipts)
        rules = ["reconstruct", "tolerant"]
        if name == "original":
            rules.insert(0, "adaptive")
        for rule in rules:
            warnings = model.detect(receipts, rule)
            score, hits = ix.score(patches, warnings)
            rows[f"{name}/{rule}"] = dict(**ledger, **metrics, **score, receipts=ix.digest(receipts),
                                        delays=[hits.get(day) for day in patches])
    return rows


def block(seed, refs):
    results = {}
    for case in ix.PANEL:
        patches, flags = model.SensorField(seed, case).generate()
        if len(patches) != ix.DAYS:
            raise ValueError("Missing daily event")
        results[case.name] = evaluate(seed, case, patches, flags, refs)
        if case == ix.PRIMARY:
            for mode in channel.MODES:
                results[f"channel-{mode}"] = evaluate(seed, case, patches, flags, refs, mode)
    return results


def summarize(blocks):
    rows = []
    for case, arms in blocks[0].items():
        for arm in arms:
            group = [b[case][arm] for b in blocks]
            counts = {k: sum(g[k] for g in group) for k in (
                "hits", "unmatched", "errors", "offered", "denied", "failed", "dropped",
                "expired", "relay_denied", "retries", "retry_denied", "received", "late",
                "queue_min", "radio_uJ", "sensing_uJ", "relay_uJ")}
            delays = sorted(t for g in group for t in g["delays"] if t is not None)
            covered = sum(g["defined_min"] for g in group)
            events = len(group) * ix.DAYS
            if len(delays) != counts["hits"] or counts["errors"] != events - len(delays) + counts["unmatched"]:
                raise ValueError("Inconsistent warning scores")
            row = dict(case=case, arm=arm, events=events, **counts, recall=len(delays) / events,
                       p95_min=delays[ceil(.95 * len(delays)) - 1] if delays else None,
                       coverage=covered / (len(group) * model.HORIZON * 64),
                       age_min=sum(g["area_min2"] for g in group) / covered if covered else None)
            rows.append(row)
    return rows


def contrasts(blocks):
    # Pointwise contrasts in the primary panel. Compare each isolated policy
    # to the same detector, including expiry under the limited relay budget.
    rows = []
    for arm in blocks[0][ix.PRIMARY.name]:
        policy, rule = arm.split("/")
        if rule == "adaptive":
            continue
        reference = "original/" + rule
        if policy == "original":
            reference = "original/adaptive" if rule == "reconstruct" else "original/reconstruct"
        if policy == "limited-deadline":
            reference = "limited/" + rule
        pairs = [(b[ix.PRIMARY.name][arm], b[ix.PRIMARY.name][reference]) for b in blocks]
        for metric in ("hits", "unmatched", "errors"):
            interval = paired_interval(a[metric] - b[metric] for a, b in pairs)
            rows.append(dict(arm=arm, reference=reference, metric=metric, **interval))
    return rows


def trace(seed, case, policy, rule):
    events = []

    def emit(minute, event, site, frame, attempt, **details):
        events.append(dict(minute=minute, event=event, site=site, frame=frame, attempt=attempt, **details))

    _, flags = model.SensorField(seed, case).generate()
    receipts, ledger = model.transport(seed, case, flags, policy, trace=emit)
    model.detect(receipts, rule, trace=emit)
    if (sum(e.get("energy_uJ", 0) for e in events) != ledger["radio_uJ"] + ledger["relay_uJ"]
            or sum(e.get("queue_min", 0) for e in events) != ledger["queue_min"]):
        raise ValueError("Trace and operation totals disagree")
    return sorted(events, key=lambda e: e["minute"])


def run(out, full):
    seeds = ix.SEEDS if full else (899,)
    archives = references("holdout" if full else "development")
    refs = {}
    for timing, path in archives.items():
        with path.open() as stream:
            rows = list(csv.DictReader(stream))
        expected = [(s, c.name) for s in seeds for c in ix.PANEL]
        if [(int(r["seed"]), r["case"]) for r in rows] != expected:
            raise ValueError("Unexpected baseline membership")
        refs[timing] = dict(zip(expected, rows, strict=True))
    sources = [Path(m.__file__) for m in (model, ix, decisions, channel, observation_freshness)]
    design = dict(cases=[c.name for c in ix.PANEL], policies={k: asdict(p) for k, p in POLICIES.items()},
                  channels=list(channel.MODES), channel_policies=list(CHANNEL_POLICIES),
                  primary=ix.PRIMARY.name, baseline_rows={k: len(v) for k, v in refs.items()})
    blocks = campaign(out, design, [*sources, *archives.values(), Path(__file__)], seeds,
                      lambda seed: block(seed, refs))
    report = out / "report"
    report.mkdir(exist_ok=True)
    for name, rows in [("summary", summarize(blocks)), ("contrasts", contrasts(blocks) if full else [])]:
        if rows:
            path = report / f"{name}.csv"
            with path.open("w", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
                writer.writeheader()
                writer.writerows(rows)
    events = trace(seeds[0], ix.PRIMARY, POLICIES["combined"], "tolerant")
    (out / "events.jsonl").write_text("".join(json.dumps(e) + "\n" for e in events))
    paths = [out / "complete.json", out / "events.jsonl", *sorted(report.glob("*.csv"))]
    record = json.loads((out / "manifest.json").read_text())
    record["digests"] = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
    (report / "record.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"Matched {sum(design['baseline_rows'].values())} baseline rows. Results in {report}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--full", action="store_true", help="replay all 40 historical calendars")
    args = parser.parse_args()
    run(args.out, args.full)
