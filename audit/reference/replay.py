# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check the first reference dataset and recompute scores without the simulator."""
from collections import defaultdict
import csv
import gzip
import json
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT), str(ROOT / "tests/maritime"), str(ROOT / "showcases/vdes/feedback")]
from research import verify_manifest
from audit.ocean.deployment.acoustic_forecast import evaluate as forecast, read_pairs
from overlap import compare, evaluate, read, require, write_trials
from showcases.observatoryxiii.run import CASES
from showcases.observatoryxiii.study import resilience, scores


def observations(folder):
    with (folder / "packets.csv").open() as stream:
        groups = defaultdict(list)
        for row in csv.DictReader(stream):
            for field in ("sent_ps", "receipt_ps", "site", "source", "scan"):
                row[field] = int(row[field]) if row[field] else None
            require(row["high"] in {"True", "False"}, "Unknown sample")
            row["high"] = row["high"] == "True"
            groups[row["case"]].append(row)
    require(tuple(groups) == CASES, "Incomplete observation matrix")
    with (folder / "summary.csv").open() as stream:
        reference = list(csv.DictReader(stream))
    require(tuple(r["case"] for r in reference) == CASES, "Incomplete outcome matrix")
    outcomes = []
    for case, expected in zip(CASES, reference):
        rows = groups[case]
        require(len(rows) == 6 and {(r["source"], r["scan"]) for r in rows} ==
                {(i, j) for i in (42, 43, 44) for j in (0, 1)}, f"{case}: missing or repeated offer")
        values = scores(rows)
        for key, value in values.items():
            require((value is None and not expected[key]) or
                    (value is not None and round(value, 9) == float(expected[key])), f"{case}: {key}")
        outcomes.append(dict(case=case, **values))
    with (folder / "resilience.csv").open() as stream:
        expected = list(csv.DictReader(stream))
    actual = resilience(outcomes)
    require(len(expected) == len(actual), "Incomplete resilience matrix")
    for recorded, calculated in zip(expected, actual):
        for key, value in calculated.items():
            field = recorded[key]
            if isinstance(value, (int, float)):
                require(round(value, 9) == float(field), f"Incorrect {key}")
            else:
                require((value or "") == field, f"Incorrect {key}")


def main():
    report = json.loads(Path(__file__).with_name("dataset.json").read_text())
    verify_manifest(ROOT, report)
    print(f"Verified {len(report['files'])} files in {report['version']}")
    acoustic = ROOT / "audit/ocean/deployment"
    results = forecast(read_pairs(acoustic / "acoustic-pairs.csv"))
    require(json.loads(json.dumps(results)) == json.loads((acoustic / "acoustic-results.json").read_text()),
            "Acoustic score mismatch")
    print("Acoustic forecasts match for both campaigns")
    source = ROOT / "audit/coexistence/overlap"
    with tempfile.TemporaryDirectory() as work:
        trace = Path(work) / "trace.events"
        trace.write_bytes(gzip.decompress((source / "trace.events.gz").read_bytes()))
        trials = read(trace, 288)
        results = [evaluate(n, trials[n], trials[n - n % 8]) for n in range(288)]
        summary, selections = compare(results)
        for name, rows in (("passes", results), ("holdout", summary), ("selected", selections)):
            table = Path(work) / (name + ".csv")
            write_trials(rows, table)
            require(table.read_bytes() == (source / table.name).read_bytes(), f"Mismatch in {name}")
    print("All 288 satellite passes and policy choices match")
    observations(ROOT / "audit/ocean/xiii")
    print("All 16 Observatory XIII packet histories reproduce the warning, freshness and resilience scores")


if __name__ == "__main__":
    main()
