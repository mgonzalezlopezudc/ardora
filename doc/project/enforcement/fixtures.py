"""Inventory native fixture evidence without inferring which branches ran."""
import argparse
import csv
import io
from pathlib import Path
import re
import sys

from models import LITERALS

ROOT = Path(__file__).resolve().parents[3]
INVENTORY = ROOT / "doc/project/audit/fixtures.csv"


def classify(source):
    # A success banner can follow disabled assertions. Count it only as output.
    assertions = len(re.findall(r"\bASSERT2?\s*\(", source))
    throws = len(re.findall(r"\bthrow\s+(?:omnetpp::)?cRuntimeError\s*\(", source))
    # The four fixture check macros throw cRuntimeError in both debug and release builds.
    throws += len(re.findall(r"\b(?:AIS|ASM|JANUS|PROTOCOL)_CHECK\s*\(", source))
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


# Match C++ sections only. Descriptions and expected output can quote failing checks.
CPP_SECTION = re.compile(
    r"^%(?:(?:activity|global|module|includes):[^\n]*|file:[^\n]*\.(?:cc|cpp|h|hpp)[ \t]*)\n"
    r"(?P<body>.*?)(?=^%[\w-]+:|\Z)", re.M | re.S)
CHECK = re.compile(r"\b(ASSERT2?|(?:AIS|ASM|JANUS|PROTOCOL)_CHECK)\s*\(([^;]*)\)\s*;")


def check_fixture(path, source):
    for section in CPP_SECTION.finditer(source):
        first_line = source.count("\n", 0, section.start("body")) + 1
        check_assertions(path, section["body"], first_line)


def check_assertions(path, source, first_line=1):
    # Digit separators in decimal integers are not character quotes.
    code = re.sub(r"(?<=\d)'(?=\d)", "_", source)
    code = LITERALS.sub(lambda match: " " * len(match[0]), code)
    for match in CHECK.finditer(code):
        macro, expression = match.groups()
        condition = expression.rsplit(",", 1)[0] if macro == "ASSERT2" else expression
        if re.fullmatch(r"[\s(]*(?:true|1)[\s)]*", condition):
            problem = "unconditional success"
        elif macro.startswith("ASSERT") and re.search(r"\+\+|--", expression):
            problem = "move the increment or decrement outside ASSERT"
        else:
            continue
        line = source.count("\n", 0, match.start()) + first_line
        raise ValueError(f"{path}:{line}: {problem}")


def inventory(root):
    stream = io.StringIO()
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(["fixture", "assertions", "runtime_errors", "verdict_candidates"])
    for category in ("unit", "module", "protocol"):
        files = sorted((root / "tests" / category).rglob("*.test"))
        if not files:
            raise ValueError(f"No {category} fixtures")
        for path in files:
            source = path.read_text()
            check_fixture(path.relative_to(root), source)
            writer.writerow([path.relative_to(root).as_posix(), *classify(source)])
    for path in (root / "tests").rglob("*"):
        if path.suffix in {".h", ".cc"} and not any(part.startswith(".") for part in path.relative_to(root).parts):
            check_assertions(path.relative_to(root), path.read_text())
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
