"""Reconcile the independent reviews with the frozen reference candidate."""

import csv
from io import StringIO
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
REVISION = "0e1ff35fd6cc3df61f5194b995539a1619c2627f"


def frozen(path):
    data = subprocess.check_output(["git", "show", f"{REVISION}:audit/{path}"], cwd=HERE)
    return list(csv.DictReader(StringIO(data.decode())))


def indexed(path, column):
    with (HERE / path).open(newline="") as stream:
        result = {}
        for row in csv.DictReader(stream):
            key = row[column]
            if key in result or not all(row.values()) or None in row:
                raise ValueError(f"{path}: duplicate key or malformed row for {key}")
            result[key] = row
        return result


def same(actual, expected, label):
    if len(set(actual)) != len(actual):
        raise ValueError(f"{label}: repeated identifier")
    if set(actual) != set(expected):
        raise ValueError(f"{label}: missing {set(expected) - set(actual)}, extra {set(actual) - set(expected)}")


def main():
    selection = {row["requirement"]: row for row in frozen("qualification/changes.csv")
                 if row["changed_direct"] or row["changed_dependency"]}
    paths = {row["evidence"]: row["fixture"] for row in frozen("baseline/inputs.csv") if row["evidence"]}
    selected = {key for row in selection.values() for key in row["evidence"].split()}
    changed = {key for row in selection.values() for field in ("changed_direct", "changed_dependency")
               for key in row[field].split()}
    requirements = indexed("requirements.csv", "ID")
    fixtures = indexed("files.csv", "Evidence")
    groups = indexed("groups.csv", "Group")
    same(requirements, selection, "requirements")
    same(fixtures, selected, "evidence files")
    same({row["Evidence"] for row in groups.values()}, selected, "group owners")
    for key, row in groups.items():
        targets = row["Requirements"].split()
        if not key.startswith(row["Evidence"] + ".") or set(targets) - selection.keys() - {"local"}:
            raise ValueError(f"Unknown group owner or requirement in {key}")
        for mode in ("Debug", "Release"):
            if row[mode] not in {"Effective", "Partial", "Indirect", "Ineffective"}:
                raise ValueError(f"Invalid {mode} judgment in {key}")
    for key, row in fixtures.items():
        if paths[key] != row["Repository_path"] or row["Changed"] != ("yes" if key in changed else "no"):
            raise ValueError(f"Incorrect fixture identity or change flag for {key}")
        same(row["Groups"].split(), [g for g, entry in groups.items() if entry["Evidence"] == key], key)
    for key, row in requirements.items():
        same(row["Cited"].split(), selection[key]["evidence"].split(), key)
        matches = [g for g, entry in groups.items() if key in entry["Requirements"].split()]
        same(row["Groups"].split(), matches, key)
        if row["Judgment"] not in {"Direct", "Bounded"}:
            raise ValueError(f"Invalid requirement judgment for {key}")
        for mode in ("Debug", "Release"):
            if row["Judgment"] == "Direct" and not any(groups[g][mode] == "Effective" for g in matches):
                raise ValueError(f"Missing effective {mode} observation for {key}")
    print(f"{REVISION[:8]} verified {len(requirements)} requirements, {len(fixtures)} files "
          f"({len(changed)} changed), {len(groups)} assertion groups")


if __name__ == "__main__":
    main()
