# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reconstruct the information available to the buoy and score the paired outages."""
import csv
from statistics import mean

from showcases.observatoryxiv.campaign import ALLOWANCE, DESIGN, OUTAGES, POLICIES, check, windows
from showcases.observatoryxiii.study import BEARERS, LIFETIME, SECOND

DELAY = dict(ter=5, sat=12, dtn=18)
COST = dict(ter=3000, sat=500, dtn=100)  # mJ, separate from metered radio loads
CHANGE = 74 * SECOND


def choose(policy, now, age, deadline, last_coast, remaining, mask):
    """Independent check of the survey rule. No opening or completion times enter here."""
    ready = [name for name, flag in BEARERS.items() if mask & flag and COST[name] <= remaining]
    if not mask:
        return "wait", "unavailable", None
    if not ready:
        return "wait", "reserve", now + SECOND if remaining else deadline
    feasible = [name for name in ready if now + DELAY[name] * SECOND < deadline]
    if not feasible:
        return "wait", "deadline", now + SECOND
    if policy == "adaptive" and remaining < 2 * COST["ter"]:
        return min(feasible, key=COST.get), "energy", None
    fastest = min(feasible, key=DELAY.get)
    if fastest != "ter" and policy in ("bounded", "adaptive"):
        recent = last_coast is not None and now - last_coast <= 12 * SECOND
        reason = "bounded" if policy == "bounded" else "recent" if recent else "probe"
        limit = (3 if reason == "probe" else 11) * SECOND
        review = now + min(SECOND, limit - age)
        if age < limit and review + DELAY[fastest] * SECOND < deadline:
            return "wait", reason, review
    return fastest, "delay", None


def reconstruct(case, policy, rows):
    """Replay the FIFO scheduler separately from the rule under test.

    The scheduler can wake an unavailable queue when a service opens, or
    free a radio on completion. The decision sees only the resulting mask.
    """
    remaining = ALLOWANCE.get(case, 18000)
    service = windows(case, policy)
    busy_until = dict.fromkeys(service, 0)
    last_coast = None
    now = 0
    queue = sorted(rows, key=lambda row: row["admission_ps"])
    for index, row in enumerate(queue):
        admitted = row["admission_ps"]
        deadline = row["sent_ps"] + LIFETIME * SECOND
        now = max(now, admitted)
        while now < deadline:
            openings = {path: max(start * SECOND, busy_until[path], now)
                        for path, (start, end) in service.items()
                        if max(busy_until[path], now) < end * SECOND}
            mask = sum(BEARERS[path] for path, t in openings.items() if t == now)
            action, reason, review = choose(policy, now, now - admitted, deadline, last_coast, remaining, mask)
            charge = COST.get(action, 0)
            yield dict(time_ps=now, source=row["source"], scan=row["scan"], queue_age_ps=now - admitted,
                       deadline_ps=deadline, queue_depth=sum(r["admission_ps"] <= now for r in queue[index:]),
                       remaining_mJ=remaining, last_coast_ps=last_coast, ready_mask=mask,
                       action=action, reason=reason, charge_mJ=charge, review_ps=review)
            if mask & BEARERS["ter"]:
                last_coast = now
            if action != "wait":
                check((row["handoff_ps"], row["bearer"], row["ready_mask"]) == (now, action, mask),
                      f"{case}/{policy}: choice and native handoff disagree")
                remaining -= charge
                busy_until[action] = row["completion_ps"]
                now += SECOND
                break
            if review is None:
                review = min(openings.values(), default=deadline)
            now = min(deadline, review)
        else:
            check(row["handoff_ps"] is None, f"{case}/{policy}: handoff after queue expiry")


def choices(path, case, policy, rows):
    with path.open() as stream:
        observed = [{key: value if key in ("action", "reason") else int(value) if value else None
                     for key, value in raw.items()} for raw in csv.DictReader(stream)]
    expected = list(reconstruct(case, policy, rows))
    check(len(observed) == len(expected), f"{case}/{policy}: missing or extra choice")
    for native, replay in zip(observed, expected):
        check(native == replay, f"{case}/{policy}: observed {native}, reconstructed {replay}")
    return observed


def counterfactual(cases):
    for policy in POLICIES:
        recovery, outage, delayed = [cases[case, policy] for case in ("CoastRestore", "NoCoast", "ShipDelay")]
        before = [r for r in recovery if r["time_ps"] < CHANGE]
        check(before and before == [r for r in outage if r["time_ps"] < CHANGE] and recovery != outage,
              f"{policy}: changing a future opening altered the past or had no effect")
        # No return channel tells this gateway when the collector reaches shore.
        check(outage == delayed, f"{policy}: a downstream contact changed local choices")


def matched_pairs(summary):
    check(tuple((row["scenario"], row["policy"]) for row in summary) == DESIGN, "Missing or duplicate run")
    cells = {(r["scenario"], r["policy"]): r for r in summary}
    pairs, resilience = [], []
    for policy in POLICIES:
        for code in OUTAGES:
            common = code[0] * 3  # keep the very same coast window in each pair
            independent, shared = cells[code, policy], cells[common, policy]
            pairs.append(dict(policy=policy, independent=code, common=common,
                              independent_warning_s=independent["warning_delay_s"],
                              common_warning_s=shared["warning_delay_s"],
                              independent_received=independent["received"], common_received=shared["received"]))
        for dependence in ("independent", "common"):
            members = [cells[p[dependence], policy] for p in pairs if p["policy"] == policy]
            delays = [r["warning_delay_s"] for r in members if r["warning_delay_s"] is not None]
            metrics = {k: mean(r[k] for r in members) for k in (
                "delivery_fraction", "fresh_fraction", "defined_fraction", "duplicates",
                "sensor_modems_J", "auv_modem_J", "buoy_modem_J", "ter_tx_J", "sat_tx_J", "attempt_mJ")}
            resilience.append(dict(policy=policy, dependence=dependence, pairs=len(members),
                                   warning_probability=len(delays) / len(members),
                                   warning_within_20s_probability=sum(t <= 20 for t in delays) / len(members),
                                   mean_delay_given_warning_s=mean(delays) if delays else None, **metrics))
    return pairs, resilience
