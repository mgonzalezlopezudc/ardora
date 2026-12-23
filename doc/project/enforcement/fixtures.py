"""Inventory native fixture evidence without inferring which branches ran."""
import argparse
import csv
import io
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[3]
INVENTORY = ROOT / "doc/project/audit/fixtures.csv"


def classify(source):
    # A success banner can follow disabled assertions. Count it only as output.
    assertions = len(re.findall(r"\bASSERT2?\s*\(", source))
    throws = len(re.findall(r"\bthrow\s+(?:omnetpp::)?cRuntimeError\s*\(", source))
    # AisCheck.h, AsmCheck.h and JanusCheck.h throw cRuntimeError in both debug and release builds.
    throws += len(re.findall(r"\b(?:AIS|ASM|JANUS)_CHECK\s*\(", source))
    targets = set(re.findall(r"^%(?:not-)?contains(?:-regex)?:\s*([^\s]+)", source, re.M))
    checks = []
    if throws:
        checks.append("exception")
    if targets - {"stdout", "stderr"}:
        checks.append("file")
    if "stderr" in targets or "%exitcode:" in source:
        checks.append("diagnostic")
    if "%postrun-command:" in source:
        checks.append("postrun")
    if "stdout" in targets:
        checks.append("stdout")
    return assertions, throws, "+".join(checks) or "exit"


def inventory(root):
    stream = io.StringIO()
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(["fixture", "assertions", "runtime_errors", "verdict_candidates"])
    for category in ("unit", "module", "protocol"):
        files = sorted((root / "tests" / category).rglob("*.test"))
        if not files:
            raise ValueError(f"No {category} fixtures")
        for path in files:
            writer.writerow([path.relative_to(root).as_posix(), *classify(path.read_text())])
    return stream.getvalue()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="refresh the tracked inventory for review")
    args = parser.parse_args()
    current = inventory(ROOT)
    if args.write:
        INVENTORY.write_text(current)
    elif not INVENTORY.exists() or current != INVENTORY.read_text():
        sys.exit("Fixture selection or checks changed. Review python3 doc/project/enforcement/fixtures.py --write and the CSV diff.")
    print(f"Native fixture inventory matches {len(current.splitlines()) - 1} files.")
