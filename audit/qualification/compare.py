"""Identify evidence changes since the requirement decisions, independently of pass counts."""

import csv
import io
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
DECISIONS = "ae4dd94fde2c4a556bf4deaf05be483d735f158c"


def records(path):
    with (HERE.parent / path).open(newline="") as stream:
        return list(csv.DictReader(stream))


def compare():
    # The input register includes working files, so compare bytes directly.
    # A Git diff alone misses untracked additions such as new helper headers.
    inputs = records("baseline/inputs.csv")
    old = subprocess.check_output(["git", "ls-tree", "-r", DECISIONS, "--", "tests",
                                   "doc/project/evidence/model/dtn"], text=True)
    blobs = {line.split("\t")[1]: line.split()[2] for line in old.splitlines()}
    paths = [r["fixture"] for r in inputs if r["comparison"] != "group"]
    current = subprocess.check_output(["git", "hash-object", "--", *paths], text=True).splitlines()
    changed = {p for p, sha in zip(paths, current, strict=True) if blobs.get(p) != sha}
    evidence = {r["evidence"]: r for r in inputs if r["evidence"]}
    buffer = io.StringIO()
    writer = csv.writer(buffer, lineterminator="\n")
    writer.writerow(["requirement", "historical_debug", "historical_release",
                     "evidence", "changed_direct", "changed_dependency"])
    affected = 0
    for row in records("conformance-current/requirements.csv"):
        ids = row["Evidence IDs"].split()
        direct = [key for key in ids if evidence[key]["fixture"] in changed]
        indirect = [key for key in ids if changed.intersection(evidence[key]["helpers"].split())]
        affected += bool(direct or indirect)
        writer.writerow([row["ID"], row["Debug"], row["Release"], " ".join(ids),
                         " ".join(direct), " ".join(indirect)])
    print(f"{affected} requirements cite changed fixtures or dependencies")
    return buffer.getvalue()


if __name__ == "__main__":
    subprocess.run([sys.executable, HERE.parent / "baseline/inventory.py"], check=True)
    target = HERE / "changes.csv"
    result = compare()
    if sys.argv[1:] == ["--write"]:
        target.write_text(result)
    elif sys.argv[1:] or target.read_text() != result:
        sys.exit("Review the historical comparison before running compare.py --write")
