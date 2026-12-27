# SPDX-License-Identifier: LGPL-3.0-or-later
"""Joint paired deployment inference. Never replace a missing pair with zero."""

import csv
import itertools
import json

import numpy as np


def contrasts(rows, design, stage):
    seeds = range(*design[stage]["seeds"])
    index = {(r["trial"], r["policy"] + "-" + r["sampling"], r["fast"]): r for r in rows}
    keys = {(s, p, f) for s in seeds for p in design["policies"] for f in (True, False)}
    if set(index) != keys or len(keys) != len(rows):
        raise ValueError("Incomplete block design")
    for metric, margin in design["margins"].items():

        def vector(policy, fast, metric=metric):
            return np.array([index[s, policy, fast][metric] for s in seeds], dtype=float)

        unavailable = metric == "perDelivery" and any(not r["delivered"] or not r[metric] for r in rows)
        for policy in design["policies"]:
            packet = vector(policy, False)
            x = vector(policy, True) - packet
            if unavailable:
                x[:] = np.nan
            elif metric == "perDelivery":
                x = x / packet
            yield metric, policy, "fast-packet", margin, x
        for a, b in design["pairs"]:
            for fast in (False, True):
                x = vector(a, fast) - vector(b, fast)
                if unavailable:
                    x[:] = np.nan
                yield metric, a + " minus " + b, "fast" if fast else "packet", 0, x


def plan(out, rows, design):
    family = list(contrasts(rows, design, "development"))
    n = len(range(*design["holdout"]["seeds"]))
    b = design["bootstrap"]
    draws = 40 * b["tailDraws"] * len(family)
    doc = {
        "family": len(family),
        "tail": 0.025 / len(family),
        "draws": draws,
        "blocks": n,
        "seed": b["seed"],
        "holdout": design["holdout"],
        "projectedSE": [
            float(np.std(x, ddof=1) / np.sqrt(n)) if np.isfinite(x).all() else None for *_, x in family
        ],
    }
    (out / "precision.json").write_text(json.dumps(doc, indent=2) + "\n")


def bounds(weights, values, tail):
    return np.quantile(weights @ values, [tail, 1 - tail], axis=0, method="linear")


def analyse(out, rows, design):
    doc = json.loads((out / "precision.json").read_text())
    family = list(contrasts(rows, design, "holdout"))
    if len(family) != doc["family"]:
        raise ValueError("Changed family")
    n = doc["blocks"]
    b = design["bootstrap"]
    rng = np.random.default_rng(doc["seed"])
    weights = rng.multinomial(n, [1 / n] * n, size=doc["draws"]).astype(float) / n
    # In each synthetic deployment all columns share a common outage or
    # Gaussian shock. Family coverage then equals coverage of one column.
    coverage = {}
    for name, p in [("normal", None), ("rare", 0.02)]:
        hit = 0
        for i in range(0, b["coverageTrials"], 16):
            size = (n, min(16, b["coverageTrials"] - i))
            values = rng.standard_normal(size) if p is None else rng.binomial(1, p, size) - p
            lo, hi = bounds(weights, values, doc["tail"])
            hit += int(np.sum((lo <= 0) & (hi >= 0)))
        coverage[name] = hit / b["coverageTrials"]
    (out / "coverage.json").write_text(json.dumps(coverage, indent=2) + "\n")
    results = []
    for metric, policy, model, margin, x in family:
        row = {
            "metric": metric,
            "policy": policy,
            "model": model,
            "margin": margin,
            "mean": None,
            "low": None,
            "high": None,
            "decision": "undefined",
            "rank": "",
        }
        results.append(row)
        if not np.isfinite(x).all():
            continue
        row["mean"] = float(np.mean(x))
        if np.ptp(x) == 0:
            row["decision"] = "inconclusive-constant"
            continue
        if np.count_nonzero(x) < b["minimumNonzero"]:
            row["decision"] = "inconclusive-sparse"
            continue
        lo, hi = bounds(weights, x, doc["tail"])
        row.update(low=lo, high=hi)
        if min(coverage.values()) < b["minimumCoverage"]:
            row["decision"] = "inconclusive-coverage"
        elif margin:
            row["decision"] = "pass" if -margin < lo and hi < margin else "fail"
        else:
            row["decision"] = "higher" if lo > 0 else "lower" if hi < 0 else "unresolved"
    for a, c in itertools.pairwise(results):
        if a["model"] == "packet":
            signs = {a["decision"], c["decision"]}
            a["rank"] = c["rank"] = (
                ("agree" if len(signs) == 1 else "opposite") if signs <= {"higher", "lower"} else "open"
            )
    with (out / "intervals.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, results[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(results)
