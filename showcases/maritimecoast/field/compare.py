#!/usr/bin/env python3
"""Compare synchronized receiver observations with a common VDES transmission list."""
import argparse
import csv
import hashlib
import io
import json
import math
import re
from collections import defaultdict
from datetime import datetime
from pathlib import Path


COMMON = ("burst", "receiver", "utc", "frequency_hz", "link_id")
GROUP = ("stratum", "receiver", "frequency_hz", "link_id")
META = ("campaign", "kind", "model_run", "measurement_source", "clock_alignment",
        "power_reference", "transmitter", "receiver_setup", "route_conditions")


def read_table(raw, fields, source):
    rows = csv.DictReader(io.StringIO(raw.decode("utf-8-sig"), newline=""), strict=True)
    if rows.fieldnames != list(fields):
        raise ValueError(f"{source} expected columns {fields}")
    result = {}
    for row in rows:
        at = f"{source} row {rows.line_num}"
        if None in row or any(row[k] is None or row[k] != row[k].strip() or
                              (not row[k] and k != "power_dbm") for k in fields):
            raise ValueError(f"{at} malformed or missing field")
        key = row["burst"], row["receiver"]
        if key in result:
            raise ValueError(f"{at} duplicate burst and receiver {key}")
        for field in ("frequency_hz", "link_id"):
            row[field] = int(row[field])
            if row[field] <= 0:
                raise ValueError(f"{at} expected positive {field}")
        if not re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d{1,6})?(?:Z|\+00:00)", row["utc"]):
            raise ValueError(f"{at} timestamp must specify UTC at up to microsecond precision")
        row["utc"] = datetime.fromisoformat(row["utc"])
        if "decoded" in fields:
            if row["decoded"] not in ("0", "1"):
                raise ValueError(f"{at} decoded must be 0 or 1")
            row["decoded"] = int(row["decoded"])
            power = row["power_dbm"]
            if power and not math.isfinite(float(power)):
                raise ValueError(f"{at} invalid power")
            row["power_dbm"] = float(power) if power else None
        result[key] = row
    return result


def summarize(pairs):
    both = [(m, f) for m, f in pairs if m is not None and f is not None]
    outcomes = [0] * 4
    errors = []
    for model, field in both:
        outcomes[2 * model["decoded"] + field["decoded"]] += 1
        if model["power_dbm"] is not None and field["power_dbm"] is not None:
            errors.append(model["power_dbm"] - field["power_dbm"])
    failed, missed, over, success = outcomes
    n = len(both)
    return {
        "opportunities": len(pairs),
        "model_only": sum(m is not None and f is None for m, f in pairs),
        "measurement_only": sum(m is None and f is not None for m, f in pairs),
        "neither": sum(m is None and f is None for m, f in pairs),
        "paired": n, "both_failed": failed, "both_decoded": success,
        "model_false_positive": over, "model_false_negative": missed,
        "paired_model_per": (failed + missed) / n if n else None,
        "paired_measured_per": (failed + over) / n if n else None,
        "paired_disagreement": (over + missed) / n if n else None,
        "power_pairs": len(errors),
        "power_bias_db": math.fsum(errors) / len(errors) if errors else None,
        "power_mae_db": math.fsum(map(abs, errors)) / len(errors) if errors else None,
        "power_rmse_db": math.sqrt(math.fsum(e * e for e in errors) / len(errors)) if errors else None,
    }


def compare(folder):
    files = ("campaign.json", "opportunities.csv", "model.csv", "measurements.csv")
    raw = {name: (folder / name).read_bytes() for name in files}
    campaign = json.loads(raw["campaign.json"])
    if not isinstance(campaign, dict) or any(not isinstance(campaign.get(k), str) or
                                             not campaign[k].strip() for k in META):
        raise ValueError(f"Missing campaign descriptions, require {META}")
    if campaign["kind"] not in ("synthetic", "field"):
        raise ValueError("kind must be synthetic or field")
    tolerance = campaign.get("time_tolerance_ms")
    if type(tolerance) not in (int, float) or not math.isfinite(tolerance) or tolerance < 0:
        raise ValueError("time_tolerance_ms must be finite and nonnegative")
    planned = read_table(raw["opportunities.csv"], COMMON + ("stratum",), "opportunities.csv")
    if not planned:
        raise ValueError("Empty transmission list")
    bursts = {}
    for entry in planned.values():
        reference = (entry["utc"], entry["frequency_hz"], entry["link_id"])
        if bursts.setdefault(entry["burst"], reference) != reference:
            raise ValueError(f"Inconsistent transmitter metadata for burst {entry['burst']}")
    samples = []
    for name in ("model.csv", "measurements.csv"):
        table = read_table(raw[name], COMMON + ("decoded", "power_dbm"), name)
        for key, observed in table.items():
            ref = planned.get(key)
            if ref is None or any(ref[k] != observed[k] for k in ("frequency_hz", "link_id")):
                raise ValueError(f"{name} unknown burst or inconsistent radio settings for {key}")
            delta = abs(observed["utc"] - ref["utc"])
            if delta.days * 86400000 + delta.seconds * 1000 + delta.microseconds / 1000 > tolerance:
                raise ValueError(f"{name} timestamp outside tolerance for {key}")
        samples.append(table)
    groups = defaultdict(list)
    for key, ref in planned.items():
        groups[tuple(ref[k] for k in GROUP)].append(tuple(table.get(key) for table in samples))
    return {
        "campaign": campaign,
        "inputs_sha256": {k: hashlib.sha256(v).hexdigest() for k, v in raw.items()},
        "groups": [{**dict(zip(GROUP, key)), **summarize(pairs)} for key, pairs in sorted(groups.items())],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="directory with campaign.json and three CSV tables")
    args = parser.parse_args()
    try:
        print(json.dumps(compare(args.folder), indent=2, allow_nan=False))
    except (OSError, ValueError, csv.Error, OverflowError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
