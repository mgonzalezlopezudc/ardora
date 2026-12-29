# SPDX-License-Identifier: LGPL-3.0-or-later
"""Paired route sensitivity using measured service times and synthetic contacts."""
import argparse
from collections import Counter
import csv
from dataclasses import asdict, dataclass
import json
from math import ceil, isclose
from pathlib import Path
import statistics
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "tests/maritime")]
from paired_campaign import campaign, paired_interval, uniform
from showcases.acousticsensitivity.channel import receive, FRAME_S
from showcases.acousticsensitivity import channel

# Cost in decijoules avoids roundoff at the last affordable handoff.
COST = {"ter": 30, "sat": 5, "dtn": 1}
POLICIES = (*COST, "contact", "energy", "hybrid")
BUDGETS = (240, 2160)
SEEDS = range(13001, 13049)


@dataclass(frozen=True)
class Offer:
    source: int
    seq: int
    sampled_s: int
    lifetime_s: int
    distance_m: int
    coast: bool
    satellite: bool
    vessel: bool
    planned_late: bool
    cancellation: bool


def workload(seed):
    for epoch in range(144):
        site, seq = epoch % 2, epoch // 2
        # Both sites see 18 alarms, with different phases to avoid simultaneous alarms.
        urgent = seq % 4 == 2 * site
        def available(name, duration, probability):
            return uniform(seed, name, epoch // duration) < probability
        yield Offer(42 + site, seq, epoch * 120, 8 if urgent else 50, (750, 1100)[site],
                    available("coast", 6, .6), available("pass", 4, .75), available("vessel", 8, .65),
                    available("late", 8, .2), available("cancel", 8, .1))


def choose(policy, ready, delay, residual, budget):
    # Only the scheduled return time is public. Unexpected cancellations are
    # realized after the bundle changes hands and are never passed to this rule.
    affordable = [b for b in ready if COST[b] <= budget]
    if policy in COST:
        return policy if policy in affordable else None
    feasible = [b for b in affordable if delay[b] < residual]
    if policy == "contact":
        return min(feasible, key=delay.get, default=None)
    if policy == "hybrid":
        if residual <= 8:
            return min(feasible, key=delay.get, default=None)
        # Keep enough charge for the next terrestrial alarm when possible.
        feasible = [b for b in feasible if budget - COST[b] >= COST["ter"]]
    elif policy != "energy":
        raise ValueError(f"unknown policy {policy}")
    return min(feasible, key=COST.get, default=None)


def record(seed, offer, hops, policy, budget, services):
    trace = dict(source=offer.source, seq=offer.seq, sampled_s=offer.sampled_s,
                 lifetime_s=offer.lifetime_s, attempts=0, route=None, received_s=None)
    age = 0.
    for hop in range(hops):
        link = receive(offer.distance_m / hops, uniform(seed, "decode", offer.source, offer.seq, hop))
        age += FRAME_S + link.delay_s
        trace["attempts"] += 1
        if not link.success:
            return dict(trace, outcome="acoustic-loss")
    # Service clock ticks once a second. Each deployment starts at an integer epoch.
    queued = ceil(age) - age
    age += queued
    ready = [name for name, up in zip(COST, (offer.coast, offer.satellite, offer.vessel)) if up]
    delay = dict(services)
    if offer.planned_late:
        delay["dtn"] += 17
    route = choose(policy, ready, delay, offer.lifetime_s - age, budget)
    trace.update(admitted_s=offer.sampled_s + age - queued, queued_s=queued, ready=ready, route=route)
    if route is None:
        return dict(trace, outcome="no-selection")
    trace["submitted_s"] = offer.sampled_s + age
    if route == "dtn":
        if age + 8 >= offer.lifetime_s:
            return dict(trace, outcome="expired")
        trace["collected_s"] = trace["submitted_s"] + 8
        if offer.cancellation:
            return dict(trace, outcome="cancelled")
    if age + delay[route] >= offer.lifetime_s:
        return dict(trace, outcome="expired")
    return dict(trace, received_s=trace["submitted_s"] + delay[route], outcome="delivered")


def score(offers, events, allowance, services):
    # Reconstruct path, charge and expiry from the ledger, without re-running choose().
    if len(events) != len(offers):
        raise ValueError("incomplete disposition ledger")
    spent = Counter()
    hits = urgent = attempts = 0
    counts = Counter()
    for offer, event in zip(offers, events, strict=True):
        if any(event[k] != getattr(offer, k) for k in ("source", "seq", "sampled_s", "lifetime_s")):
            raise ValueError("changed observation identity")
        route = event["route"]
        outcome = event["outcome"]
        counts[outcome] += 1
        attempts += event["attempts"]
        if not 1 <= event["attempts"] <= 2:
            raise ValueError("invalid underwater attempt count")
        if route is not None:
            spent[offer.source] += COST[route]
            available = {"ter": offer.coast, "sat": offer.satellite, "dtn": offer.vessel}
            if spent[offer.source] > allowance or not available[route] or route not in event["ready"]:
                raise ValueError("unavailable service or overspend")
            start = event["submitted_s"]
            end = offer.sampled_s + offer.lifetime_s
            if not offer.sampled_s < event["admitted_s"] <= start or start != ceil(event["admitted_s"]):
                raise ValueError("noncausal submission")
            collected = route == "dtn" and start + 8 < end
            if event.get("collected_s") != (start + 8 if collected else None):
                raise ValueError("incorrect vessel pickup")
            arrival = start + services[route] + (17 if route == "dtn" and offer.planned_late else 0)
            if collected and offer.cancellation:
                expected = "cancelled"
            else:
                expected = "expired" if arrival >= end else "delivered"
            if outcome != expected:
                raise ValueError("disposition inconsistent with schedule")
        elif outcome not in ("no-selection", "acoustic-loss"):
            raise ValueError("disposition disagrees with handoff")
        received = event["received_s"]
        if (received is not None) != (outcome == "delivered"):
            raise ValueError("inconsistent receipt")
        if received is not None:
            if not isclose(received, arrival, rel_tol=0, abs_tol=1e-10):
                raise ValueError("receipt outside service schedule")
            hits += 1
            urgent += offer.lifetime_s == 8
    return dict(hits=hits, urgent=urgent, acoustic_loss=counts["acoustic-loss"],
                no_selection=counts["no-selection"], expired=counts["expired"], cancelled=counts["cancelled"],
                surface_j=sum(spent.values()) / 10, acoustic_attempts=attempts)


def block(seed, services):
    observations = list(workload(seed))
    arms = []
    for allowance in BUDGETS:
        for hops in (1, 2):
            for policy in POLICIES:
                remaining = {42: allowance, 43: allowance}
                events = []
                for item in observations:
                    event = record(seed, item, hops, policy, remaining[item.source], services)
                    remaining[item.source] -= COST.get(event["route"], 0)
                    events.append(event)
                arms.append(dict(budget_j=allowance / 10, hops=hops, policy=policy,
                                 metrics=score(observations, events, allowance, services), events=events))
    return dict(offers=[asdict(item) for item in observations], arms=arms)


def summarize(blocks):
    for group in zip(*(b["arms"] for b in blocks), strict=True):
        arm = group[0]
        key = {k: arm[k] for k in ("budget_j", "hops", "policy")}
        if any(any(other[k] != v for k, v in key.items()) for other in group):
            raise ValueError("unpaired arm")
        reference = [next(a for a in b["arms"] if a["budget_j"] == arm["budget_j"] and
                          a["hops"] == arm["hops"] and a["policy"] == "contact") for b in blocks]
        effect = paired_interval(a["metrics"]["hits"] - r["metrics"]["hits"] for a, r in zip(group, reference))
        means = {k: round(statistics.fmean(a["metrics"][k] for a in group), 4) for k in arm["metrics"]}
        yield dict(**key, **means, **{k: round(v, 4) for k, v in effect.items()})


def service_delays(native):
    services = {}
    for case, bearer, mask in (("RelayTer", "ter", 14), ("RelaySat", "sat", 12), ("Collect", "dtn", 8)):
        row = native[case]
        duration = row["service_s"]
        if (row["bearer"] != bearer or row["ready_mask"] != mask or not 0 < duration < 49
                or not isclose(row["receipt_s"], 64 + duration, rel_tol=0, abs_tol=1e-10)
                or bearer == "dtn" and not 34 <= duration < 38):
            raise ValueError(f"{case}: inconsistent native service")
        services[bearer] = duration
    return services


def run(out, controls):
    services = service_delays(json.loads(controls.read_text()))
    design = dict(epochs=144, interval_s=120, policies=POLICIES, costs_dj=COST, budgets_dj=BUDGETS, delays_s=services)
    blocks = campaign(out, design, [Path(__file__), Path(channel.__file__), controls], SEEDS,
                      lambda seed: block(seed, services))
    rows = list(summarize(blocks))
    with (out / "routes.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--controls", type=Path, default=ROOT / "audit/ocean/contactstudy/controls.json")
    args = parser.parse_args()
    run(args.out, args.controls)
