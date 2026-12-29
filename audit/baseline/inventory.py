"""Reconcile the historical requirement map with the checkout, without assigning new verdicts."""

import argparse
import csv
import difflib
import hashlib
import io
import os
import re
import subprocess
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
REVIEW = HERE.parent / "conformance-current"
TLS = {"S01": "doc/project/evidence/model/dtn/verify_tcpcl_tls.py",
       "S02": "doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py"}


def records(name):
    with (REVIEW / name).open(newline="") as stream:
        return list(csv.DictReader(stream))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def dependencies(path):
    """Follow local quoted headers and external Python post-run checks."""
    seen = {path}
    pending = [path]
    while pending:
        source = pending.pop()
        text = source.read_text()
        # opp_test generates C++ two levels below the suite and adds the suite to -I.
        base = source.parent
        for name in re.findall(r'^\s*#include\s+"([^"]+)"', text, re.M):
            if name.startswith(("inet/", "ardora/", "omnetpp/")):
                continue
            target = base / name
            if source.suffix == ".test" and name.startswith("../../"):
                target = base / name[6:]
            target = Path(os.path.normpath(target))
            if not target.is_file():
                raise ValueError(f"{source}: missing header {target}")
            if target not in seen:
                seen.add(target)
                pending.append(target)
        for name in re.findall(r"^%postrun-command: python3 (\.\./\S+\.py)", text, re.M):
            seen.add(Path(os.path.normpath(base / "work" / "case" / name)))
    return sorted(seen - {path})


def inventory():
    indexed = {}
    for row in records("tests.csv") + records("fixture-refresh.csv"):
        key, path = row["ID"], Path(row["Repository path"])
        if key in indexed and indexed[key][0] != path:
            raise ValueError(f"Reassigned fixture ID {key}")
        indexed[key] = path, row["SHA256"]
    paths = {path: key for key, (path, _) in indexed.items()}
    if len(paths) != len(indexed):
        raise ValueError("Duplicate fixture path")
    linked = defaultdict(list)
    requirements = records("requirements.csv")
    if len({r["ID"] for r in requirements}) != len(requirements):
        raise ValueError("Duplicate requirement ID")
    for row in requirements:
        ids = row["Evidence IDs"].split()
        if not ids and row["Debug"] != "Outside the selected profile":
            raise ValueError(f"Missing evidence for {row['ID']}")
        for key in ids:
            if key not in indexed and key not in TLS:
                raise ValueError(f"Unknown evidence {key}")
            linked[key].append(row["ID"])

    names = subprocess.check_output(["git", "ls-files", "-z", "--cached", "--others",
                                     "--exclude-standard", "--", "tests", "src/ardora"], text=True)
    files = {Path(p) for p in names.split("\0") if p}
    fixtures = {p for p in files if p.suffix == ".test"}
    if paths.keys() - fixtures:
        raise ValueError(f"Missing indexed fixtures {paths.keys() - fixtures}")
    rows = []
    helpers = set()
    for path in sorted(fixtures):
        key = paths.get(path, "")
        sha = digest(path)
        status = "new" if not key else "same" if sha == indexed[key][1] else "changed"
        deps = dependencies(path)
        helpers.update(deps)
        rows.append((path, key, " ".join(linked[key]), status, sha, " ".join(map(str, deps))))
    for key, path in TLS.items():
        rows.append((path, key, " ".join(linked[key]), "supplement", digest(Path(path)), ""))
    for path in sorted(helpers):
        rows.append((path, "", "", "helper", digest(path), ""))
    for mode in ("Debug", "Release"):
        print(mode, "historical decisions", dict(Counter(r[mode] for r in requirements)))
    print(len(fixtures), "fixtures", dict(Counter(row[3] for row in rows)))
    return rows, files


def dashboard(rows):
    by_id = {key: (path, status) for path, key, _, status, _, _ in rows if key}
    lines = ["# Requirement dashboard", "",
             "Grades come from the [historical review](../conformance-current/requirements.csv). "
             "Follow an evidence ID to its current file. Bold IDs identify changes to fixture text "
             "since the last indexed hash. See the [baseline](README.md) for shared input checks "
             "and the [V55 replay](v55.md) for execution results.", ""]
    families = defaultdict(list)
    for row in records("requirements.csv"):
        families[row["Source"]].append(row)
    for source, items in families.items():
        lines.extend([f"## {source}", "", "| ID | Clause | Role or trigger | Debug | Release | Evidence |",
                      "|---|---|---|---|---|---|"])
        for row in items:
            links = []
            for key in row["Evidence IDs"].split():
                path, status = by_id[key]
                label = f"**{key}**" if status == "changed" else key
                links.append(f"[{label}](../../{path})")
            fields = [row[k].replace("|", r"\|") for k in ("ID", "Clause", "Role or trigger", "Debug", "Release")]
            lines.append("| " + " | ".join(fields + [" ".join(links) or "—"]) + " |")
        lines.append("")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="replace the saved input inventory")
    args = parser.parse_args()
    os.chdir(HERE.parents[1])
    rows, files = inventory()
    # Broad fingerprints catch changes outside the quoted include graph.
    groups = {
        "model": [p for p in files if p.is_relative_to("src/ardora")],
        "support": [p for p in files if p.is_relative_to("tests") and
                    p.suffix not in {".test", ".md"}],
        "review": [REVIEW / name for name in ("tests.csv", "fixture-refresh.csv", "requirements.csv")],
    }
    for group, members in groups.items():
        h = hashlib.sha256()
        for p in sorted(members):
            h.update(f"{p.resolve().relative_to(Path.cwd())}\0{digest(p)}\n".encode())
        rows.append((group, "", "", "group", h.hexdigest(), ""))
    output = io.StringIO()
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["fixture", "evidence", "requirements", "comparison", "sha256", "helpers"])
    writer.writerows(rows)
    changed = False
    for name, result in [("inputs.csv", output.getvalue()), ("requirements.md", dashboard(rows))]:
        target = HERE / name
        if args.write:
            target.write_text(result)
        else:
            saved = target.read_text()
            if result != saved:
                changed = True
                print("".join(difflib.unified_diff(saved.splitlines(True), result.splitlines(True),
                                                   name, "checkout", n=0)))
    if changed:
        raise SystemExit("Evidence inputs changed. Review the differences before refreshing the baseline.")


if __name__ == "__main__":
    main()
