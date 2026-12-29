"""Reconcile current follow-ups with the bounded rows of the earlier assessment."""
from collections import Counter
import csv
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def verify(rows, baseline):
    bounded = {r["ID"]: r for r in baseline if r["Judgment"] == "Bounded"}
    if Counter(r["Requirement"] for r in rows) != Counter(bounded.keys()):
        raise ValueError("Expected one follow-up per bounded finding")
    for row in rows:
        key = row["Requirement"]
        previous = bounded[key]
        for field, column in (("Clause", "Clause"), ("Candidate groups", "Groups"), ("Candidate limit", "Scope")):
            if row[field] != previous[column]:
                raise ValueError(f"{key}: changed {field}")
        paths = row["Current fixtures"].split()
        if not paths or not row["Current evidence"].strip() or not row["Disposition"].strip():
            raise ValueError(f"{key}: incomplete evidence")
        for path in paths:
            if not (ROOT / path).is_file():
                raise ValueError(f"{key}: missing {path}")
    return Counter(row["Disposition"] for row in rows)


if __name__ == "__main__":
    with (HERE / "requirements.csv").open(newline="") as followups, \
            (HERE.parent / "reassessment/requirements.csv").open(newline="") as original:
        print(verify(list(csv.DictReader(followups)), csv.DictReader(original)))
