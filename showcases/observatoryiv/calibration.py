#!/usr/bin/env python3
"""Synthetic exercise of the acoustic field qualification gate; no field fitting."""

import argparse
import copy
import hashlib
import itertools
import json
import math
import random
from collections import Counter, defaultdict
from pathlib import Path

EDGES = (-3.0, -1.0, 1.0, 3.0)
CENTERS = tuple((a + b) / 2 for a, b in itertools.pairwise(EDGES))
COLLECTION = "u59-synthetic-v1"
ALPHA, TOLERANCE = 0.05, 0.10


def require(condition, message):
    if not condition:
        raise ValueError(message)


def group_split(groups):
    ordered = sorted(groups, key=lambda g: (hashlib.sha256((COLLECTION + "\0" + g).encode()).digest(), g))
    n = len(ordered) * 3 // 5
    return {g: ("calibration" if i < n else "holdout") for i, g in enumerate(ordered)}


def bin_of(x):
    require(isinstance(x, (int, float)) and not isinstance(x, bool) and math.isfinite(x), "invalid statistic")
    for i, (a, b) in enumerate(itertools.pairwise(EDGES)):
        if a <= x < b or (i == len(CENTERS) - 1 and x == b):
            return i
    raise ValueError("statistic outside declared bins")


def inventory(rows):
    require(rows, "empty inventory")
    ids, groups = set(), set()
    for r in rows:
        require(
            isinstance(r.get("group"), str)
            and r["group"]
            and isinstance(r.get("receiver"), str)
            and r["receiver"]
            and isinstance(r.get("offer"), str)
            and r["offer"],
            "missing identity",
        )
        key = (r["group"], r["receiver"], r["offer"])
        require(key not in ids, "duplicate offer")
        ids.add(key)
        groups.add(r["group"])
        require(r.get("profile") == "synthetic-64-bit-mean-snir", "profile mismatch")
        require(r.get("eligible") in (True, False) and type(r.get("eligible")) is bool, "unknown eligibility")
        if r["eligible"]:
            bin_of(r.get("snir_db"))
    split = group_split(groups)
    require(all(r.get("split") == split[r["group"]] for r in rows), "invalid or leaking group split")
    require(
        all(sum(s == part for s in split.values()) >= 20 for part in ("calibration", "holdout")),
        "too few independent groups",
    )
    for part in ("calibration", "holdout"):
        for b in range(len(CENTERS)):
            selected = [
                r
                for r in rows
                if r["eligible"]
                and r["split"] == part
                and bin_of(r["snir_db"]) == b
                and (part != "holdout" or CENTERS[0] <= r["snir_db"] <= CENTERS[-1])
            ]
            require(len(selected) >= 30 and len({r["group"] for r in selected}) >= 10, "insufficient bin support")
            if part == "holdout":
                counts = Counter(r["group"] for r in selected)
                n = len(selected)
                effective = 1 / sum((v / n) ** 2 for v in counts.values())
                require(
                    math.sqrt(math.log(2 * len(CENTERS) / ALPHA) / (2 * effective)) <= TOLERANCE,
                    "insufficient effective holdout groups",
                )
    return split


def joined(rows, outcomes):
    indexed = {}
    for o in outcomes:
        key = (o.get("group"), o.get("receiver"), o.get("offer"))
        require(key not in indexed, "duplicate outcome")
        indexed[key] = o
    expected = {(r["group"], r["receiver"], r["offer"]) for r in rows}
    require(set(indexed) == expected, "missing or unexpected outcome")
    for r in rows:
        o = indexed[(r["group"], r["receiver"], r["offer"])]
        if r["eligible"]:
            require(type(o.get("detected")) is bool and type(o.get("success")) is bool, "missing eligible outcome")
            require(o["detected"] or not o["success"], "undetected success")
    return indexed


def run(rows, outcomes):
    split = inventory(rows)  # outcomes are not inspected until the design passes
    indexed = joined(rows, outcomes)

    def selected(part, b):
        return [
            r
            for r in rows
            if r["eligible"]
            and r["split"] == part
            and bin_of(r["snir_db"]) == b
            and (part != "holdout" or CENTERS[0] <= r["snir_db"] <= CENTERS[-1])
        ]

    def failure(r):
        return 1 - int(indexed[(r["group"], r["receiver"], r["offer"])]["success"])

    calibration = [selected("calibration", b) for b in range(len(CENTERS))]
    knots = [sum(map(failure, items)) / len(items) for items in calibration]
    baseline = sum(sum(map(failure, items)) for items in calibration) / sum(map(len, calibration))

    def predict(x):
        require(CENTERS[0] <= x <= CENTERS[-1], "outside supported domain")
        for i in range(len(CENTERS) - 1):
            if x <= CENTERS[i + 1]:
                t = (x - CENTERS[i]) / (CENTERS[i + 1] - CENTERS[i])
                return knots[i] * (1 - t) + knots[i + 1] * t
        return knots[-1]

    bins, all_holdout = [], []
    for b in range(len(CENTERS)):
        items = selected("holdout", b)
        all_holdout.extend(items)
        grouped = defaultdict(list)
        for r in items:
            grouped[r["group"]].append(failure(r) - predict(r["snir_db"]))
        n = len(items)
        residual = sum(sum(v) for v in grouped.values()) / n
        sum_w2 = sum((len(v) / n) ** 2 for v in grouped.values())
        half = math.sqrt(math.log(2 * len(CENTERS) / ALPHA) * sum_w2 / 2)
        bins.append(
            {
                "bin": b,
                "calibration_attempts": len(calibration[b]),
                "holdout_attempts": n,
                "holdout_groups": len(grouped),
                "effective_groups": 1 / sum_w2,
                "calibration_failure_rate": knots[b],
                "holdout_failure_rate": sum(map(failure, items)) / n,
                "mean_prediction": sum(predict(r["snir_db"]) for r in items) / n,
                "residual": residual,
                "half_width": half,
                "interval": [residual - half, residual + half],
            }
        )
    successes = sum(1 - failure(r) for r in all_holdout)
    require(successes >= 5 and len(all_holdout) - successes >= 5, "insufficient holdout outcomes")
    counts = Counter()
    for r in rows:
        counts["scheduled"] += 1
        if r["eligible"]:
            o = indexed[(r["group"], r["receiver"], r["offer"])]
            counts["eligible"] += 1
            counts["detected"] += o["detected"]
            counts["decoded"] += o["success"]
            counts["missed_detections"] += not o["detected"]
        else:
            counts["ineligible"] += 1
    return {
        "groups": dict(Counter(split.values())),
        "counts": dict(counts),
        "bins": bins,
        "holdout_brier": sum((failure(r) - predict(r["snir_db"])) ** 2 for r in all_holdout) / len(all_holdout),
        "holdout_constant_brier": sum((failure(r) - baseline) ** 2 for r in all_holdout) / len(all_holdout),
        "excluded_holdout_outer_half_bins": sum(
            1
            for r in rows
            if r["eligible"] and r["split"] == "holdout" and not CENTERS[0] <= r["snir_db"] <= CENTERS[-1]
        ),
        "equivalent_on_synthetic_mix": all(abs(b["residual"]) + b["half_width"] <= TOLERANCE for b in bins),
    }


def fixture():
    rng = random.Random(5901)
    groups = [f"g{i:04}" for i in range(2100)]
    split = group_split(groups)
    rows = []
    outcomes = []
    for g in groups:
        for b, x in enumerate(CENTERS):
            row = {
                "group": g,
                "receiver": "r1",
                "offer": f"bin{b}",
                "profile": "synthetic-64-bit-mean-snir",
                "eligible": True,
                "snir_db": x,
                "split": split[g],
            }
            # Missed detection is a failure, never omitted from the denominator.
            detected = rng.random() >= 0.05
            success = detected and rng.random() >= (0.60, 0.35, 0.10)[b]
            rows.append(row)
            outcomes.append(
                {k: row[k] for k in ("group", "receiver", "offer")} | {"detected": detected, "success": success}
            )
        row = {
            "group": g,
            "receiver": "r1",
            "offer": "ineligible",
            "profile": "synthetic-64-bit-mean-snir",
            "eligible": False,
            "snir_db": None,
            "split": split[g],
        }
        rows.append(row)
        outcomes.append({k: row[k] for k in ("group", "receiver", "offer")} | {"detected": None, "success": None})
    return rows, outcomes


def controls(rows, outcomes):
    results = {}

    def reject(name, change):
        r, o = copy.deepcopy(rows), copy.deepcopy(outcomes)
        change(r, o)
        try:
            run(r, o)
        except ValueError as exc:
            results[name] = str(exc)
        else:
            raise AssertionError(f"mutation accepted: {name}")

    reject("unknown_eligibility", lambda r, o: r[0].update(eligible=None))
    reject("missing_statistic", lambda r, o: r[0].update(snir_db=None))
    reject("wrong_profile", lambda r, o: r[0].update(profile="other"))
    reject(
        "split_leak", lambda r, o: r[0].update(split="holdout" if r[0]["split"] == "calibration" else "calibration")
    )
    reject("duplicate_offer", lambda r, o: r.append(copy.deepcopy(r[0])))
    reject("missing_outcome", lambda r, o: o.pop())
    reject("duplicate_outcome", lambda r, o: o.append(copy.deepcopy(o[0])))
    reject("unknown_outcome", lambda r, o: o[0].update(success=None))
    reject("missing_bin", lambda r, o: r.__setitem__(slice(None), [x for x in r if x["offer"] != "bin2"]))
    # Correlated replicated attempts do not increase the effective group count.
    h10 = math.sqrt(math.log(120) / 20)
    h239 = math.sqrt(math.log(120) / (2 * 239))
    h240 = math.sqrt(math.log(120) / (2 * 240))
    require(
        h10 > 0.1 and h239 > 0.1 and h240 < 0.1 and 0.02 + math.sqrt(math.log(120) / 600) > 0.1,
        "bound controls failed",
    )
    require(
        sum((30 / 300) ** 2 for _ in range(10)) == sum((3 / 30) ** 2 for _ in range(10)),
        "replication changed weights",
    )
    results["group_bound_controls"] = {
        "10_groups_half_width": h10,
        "239_groups_half_width": h239,
        "240_groups_half_width": h240,
        "300_groups_residual_0.02_rejected": True,
    }
    # Independent arithmetic control from the qualification document.
    detected = [True] * 80 + [False] * 20
    success = [True] * 60 + [False] * 40
    require(
        sum(not x for x in success) / 100 == 0.4
        and sum(not success[i] for i in range(80)) / 80 == 0.25
        and sum(detected) == 80,
        "missed detection denominator",
    )
    results["missed_detection_control"] = {
        "attempts": 100,
        "detections": 80,
        "decodes": 60,
        "attempt_failure_rate": 0.4,
        "detected_only_failure_rate": 0.25,
    }
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    rows, outcomes = fixture()
    summary = run(rows, outcomes)
    checks = controls(rows, outcomes)
    result = {
        "kind": "synthetic only; no empirical profile",
        "seed": 5901,
        "collection": COLLECTION,
        "edges_db": EDGES,
        "centers_db": CENTERS,
        "alpha": ALPHA,
        "tolerance": TOLERANCE,
        "field_screen": {
            "candidate": "SODAC JANUS MF, optimistic 80 independent cycles",
            "maximum_holdout_groups": 32,
            "minimum_per_bin": 240,
            "best_half_width": math.sqrt(math.log(120) / 64),
            "status": "blocked before decoding; no field outcomes inspected",
        },
        "synthetic": summary,
        "controls": checks,
    }
    args.output.mkdir(parents=True, exist_ok=False)
    for name, data in (("inventory.json", rows), ("outcomes.json", outcomes)):
        content = (json.dumps(data, sort_keys=True, separators=(",", ":")) + "\n").encode()
        (args.output / name).write_bytes(content)
        result.setdefault("sha256", {})[name] = hashlib.sha256(content).hexdigest()
    (args.output / "results.json").write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    print(
        json.dumps(
            {
                "output": str(args.output / "results.json"),
                "synthetic_equivalent": summary["equivalent_on_synthetic_mix"],
                "controls": len(checks),
            },
            sort_keys=True,
        )
    )


if __name__ == "__main__":
    main()
