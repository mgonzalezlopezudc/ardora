"""Reconcile immutable v0.1.0 evidence and primary source locators."""
import argparse
from collections import Counter, defaultdict
import csv
from hashlib import sha256
import io
import os
import re
from pathlib import Path
import sqlite3
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
REV = "507128a052604237db6014096a8735d7fa98b3e6"
SOURCES = {"V": ("vdes", "itu/itu-r-m2092-2"), "A": ("ais", "itu/itu-r-m1371-6"),
           "B": ("bpv7", "ietf/rfc9171"), "T": ("tcpcl", "ietf/rfc9174"), "J": ("janus", "nato/janus")}


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def rows(path, key="ID"):
    data = git("show", REV + ":audit/" + path + ".csv").decode()
    records = list(csv.DictReader(io.StringIO(data)))
    index = {r[key]: r for r in records}
    if len(index) != len(records):
        raise ValueError(f"duplicate key in {path}")
    return index


def emit(name, header, records, write):
    stream = io.StringIO()
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(header.split())
    writer.writerows(records)
    target = HERE / (name + ".csv")
    data = stream.getvalue().encode()
    if write:
        target.write_bytes(data)
    elif target.read_bytes() != data:
        raise ValueError(f"stale {target}")


def evidence(write):
    old = rows("conformance-current/tests")
    paths = {r["Repository path"]: key for key, r in old.items()}
    if len(paths) != len(old):
        raise ValueError("Duplicate historical path")
    files = git("ls-tree", "-r", "--name-only", REV, "tests").decode().splitlines()
    current = {p for p in files if p.endswith(".test")}
    changes = {}
    fixtures = []
    for path in sorted(current | paths.keys()):
        key = paths.get(path, "")
        digest = sha256(git("show", REV + ":" + path)).hexdigest() if path in current else ""
        state = ("removed" if not digest else "added" if not key else
                 "identical" if digest == old[key]["SHA256"] else "changed")
        fixtures.append([path, key, state, digest])
        if key:
            changes[key] = state
    print("Fixture files", Counter(r[2] for r in fixtures))
    emit("fixtures", "path old_id comparison release_sha256", fixtures, write)

    requirements = rows("conformance-current/requirements")
    review = rows("reassessment/requirements")
    followup = rows("phase-b/requirements", "Requirement")
    reports = ["phase-g/README.md", "phase-g/vdes/README.md"]
    observed = Counter(key for path in reports for key in re.findall(
        r"^\| ([ABTV]\d{2})\b", git("show", REV + ":audit/" + path).decode(), re.MULTILINE))
    expected = Counter(k for k, r in followup.items() if r["Disposition"] == "remaining test opportunity")
    if observed != expected:
        raise ValueError("Phase G and Phase B disagree")
    if not review.keys() <= requirements.keys():
        raise ValueError("Unknown reassessment ID")
    if set(followup) != {k for k, r in review.items() if r["Judgment"] == "Bounded"}:
        raise ValueError("Phase B and reassessment disagree")
    # The TLS evidence consists of scripts, outside the native file index.
    scripts = rows("reassessment/files", "Evidence")
    for key in ("S01", "S02"):
        git("cat-file", "-e", REV + ":" + scripts[key]["Repository_path"])
    result = []
    for key, r in requirements.items():
        ids = r["Evidence IDs"].split()
        drift = [i for i in ids if i not in {"S01", "S02"} and changes[i] != "identical"]
        decision = followup.get(key, {}).get("Disposition", "")
        result.append([key, r["Source"], r["Clause"], r["Force"], r["Debug"], r["Release"],
                       " ".join(ids), " ".join(drift), review.get(key, {}).get("Judgment", ""),
                       decision, key if key in observed else ""])
    print("Historical release judgments", Counter(r[5] for r in result))
    print("Rows citing changed or removed files", sum(bool(r[7]) for r in result))
    emit("history", "id source locator force old_debug old_release old_ids changed_ids rc1 phase_b phase_g", result, write)
    return requirements


# Expand shorthand, table-only references and ranges into indexed clause labels.
# These anchors locate material. They imply neither applicability nor coverage.
EXPANDED = {
    "A01": "A2-3.1.1.1 A2-3.1.1.2 A2-3.1.1.3 A2-3.1.1.4",
    "A03": "A2-3.1.1.3 A2-3.1.1.4", "A04": "A2-3.1.3.3.1 A2-3.1.3.3.2",
    "A09": "A2-2.3 A2-2.4 " + " ".join(f"A2-3.2.2.{i}" for i in range(2, 8)),
    "A11": "A1-4", "A12": "A1-4", "A13": "A1-4", "A14": "A1-4",
    "A17": "A2-3.3.5.2.1 A2-3.3.5.2.2", "A31": "A6-4.3.1.1.1 A6-4.3.1.1.2",
    "A51": "A7-3.1 A7-3.3 A7-3.16 A7-3.22", "A55": "A7-3.14 A7-3.18 A7-3.20 A7-3.21",
    "V12": "A3-4.5.7.7 A3-4.5.7.8", "V16": "A3-6.3.2 A3-6.3.3", "V23": "A3-7.10",
    "V37": "A4-4.21 A4-4.21.1", "V46": "A5-3.5.1 A5-3.5.2 A5-3.5.3 A5-3.5.4",
    "V56": "A2-1.2.7 A3-7.4 A3-7.5 A3-7.8", "V58": "A2 A3-3", "V59": "A5-3.7",
    "V61": "A5-3.10.1 A5-3.10.2", "V62": "A5-3.1.10 A5-3.10.3 A5-3.10.4",
    "J10": "2.1.1 B", "J11": "2.1.1 C", "J16": "E", "T08": "5.2 5.2.1 5.2.2",
}


def anchors(key, locator):
    if key in EXPANDED:
        return EXPANDED[key].split()
    if "§" in locator:
        locator = locator.split("§")[-1]
    main = re.split(r" (?:Table|Fig|step)", locator)[0].rstrip(",")
    return re.split(r", |\. |–", main)


def sources(requirements, write):
    lookup = ROOT / ".agents/skills/ardora-standards/scripts/lookup"
    archive = Path(os.environ.get("ARDORA_STANDARDS_ROOT") or ROOT.parent / "ardora-standards")
    records = []
    hashes = []
    for prefix, (name, folder) in SOURCES.items():
        subprocess.run([lookup, name, "status"], check=True, stdout=subprocess.PIPE)
        citations = defaultdict(list)
        for key, row in requirements.items():
            if key.startswith(prefix):
                for label in anchors(key, row["Clause"]):
                    citations[label].append(key)
        index = archive / "processed" / folder / "index.sqlite"
        db = sqlite3.connect(index.resolve().as_uri() + "?mode=ro", uri=True)
        clauses = db.execute("""
            SELECT label,min(pdf_page_start),max(pdf_page_end),source_sha256
            FROM nodes JOIN node_spans USING(node_id) WHERE kind='clause'
            GROUP BY nodes.node_id ORDER BY min(pdf_page_start),min(start_offset),label
        """).fetchall()
        db.close()
        digest, = {r[3] for r in clauses}
        hashes.append([name, digest])
        print(name, len(clauses), "indexed clauses,", len(citations), "anchored")
        for label, start, end, _ in clauses:
            records.append([name, label, start, end, " ".join(citations.pop(label, []))])
        if citations:
            raise ValueError(dict(citations))
    emit("sources", "standard source_sha256", hashes, write)
    emit("clauses", "standard clause first_page last_page historical_ids", records, write)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="regenerate the tables")
    parser.add_argument("--offline", action="store_true", help="only compare Git evidence")
    args = parser.parse_args()
    inventory = evidence(args.write)
    if not args.offline:
        sources(inventory, args.write)
