"""Check literal NED names and common sources of nondeterminism in model code."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[3]
# Restrict the scan to direct calls. For example, simulation clocks may have a time() method.
AMBIENT = re.compile(
    r"(?<![.>:\w])(?:std::)?(?:rand|srand|time|gettimeofday)\s*\("
    r"|\b(?:std::)?random_device\b"
    r"|\b(?:system_clock|steady_clock|high_resolution_clock)\s*::\s*now\s*\(")
LITERALS = re.compile(r'//[^\n]*|/\*.*?\*/|R"(?P<tag>\w*)\(.*?\)(?P=tag)"|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
LOOKUP = re.compile(r'\b(par|registerSignal)\s*\(\s*"([\w]+)"\s*\)')


def source_problems(text, names):
    # Preserve offsets so a lookup in a comment cannot be mistaken for code.
    code = LITERALS.sub(lambda match: " " * len(match[0]), text)
    for match in AMBIENT.finditer(code):
        yield match.start(), "ambient clock or random source"
    for match in LOOKUP.finditer(text):
        if code[match.start()] != " " and match[2] not in names[match[1]]:
            yield match.start(), f"no NED declaration found for {match[0]}"


def problems(root, inet):
    if not (inet / "src/inet").is_dir():
        raise ValueError("Set INET_ROOT to the upstream checkout")
    names = {"par": set(), "registerSignal": set()}
    for folder in [inet / "src/inet", *(root / f for f in (root / ".nedfolders").read_text().splitlines())]:
        for path in folder.rglob("*.ned"):
            text = re.sub(r"//[^\n]*|/\*.*?\*/", "", path.read_text(), flags=re.S)
            names["par"].update(re.findall(r"\b(?:bool|int|string|double|xml|object)\s+(\w+)", text))
            names["registerSignal"].update(re.findall(r"@signal\[(\w+)\]", text))
            if path.is_relative_to(root / "src") and re.search(r"@signal\[\w+\]\(type=object\)", text):
                yield f"{path.relative_to(root)}: use a registered signal type"
    for path in sorted((root / "src/ardora").rglob("*")):
        if path.suffix not in (".cc", ".h", ".icc") or "vendor" in path.parts or path.stem.endswith("_m"):
            continue
        text = path.read_text()
        for offset, issue in source_problems(text, names):
            line = text.count("\n", 0, offset) + 1
            yield f"{path.relative_to(root)}:{line}: {issue}"


if __name__ == "__main__":
    errors = list(problems(ROOT, Path(sys.argv[1]).resolve()))
    if errors:
        sys.exit("\n".join(errors))
    print("Literal NED names and model determinism checks passed.")
