"""Offline checks for the selected standards archive and source pins."""
import csv
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
EVIDENCE = ROOT / "doc/project/evidence"
LOOKUP = ROOT / ".agents/skills/ardora-standards/scripts/lookup"


def table(path, heading):
    """Read one simple pipe table by its first column heading."""
    lines = iter(path.read_text(encoding="utf-8").splitlines())
    for line in lines:
        if line.startswith(f"| {heading} |"):
            break
    else:
        raise ValueError(f"{path}: missing {heading} table")
    next(lines)  # Alignment row
    for line in lines:
        if not line.startswith("|"):
            break
        yield [cell.strip() for cell in line.strip("|").split("|")]


def pins():
    for key, name, pages, clause, digest in table(EVIDENCE / "standard/archive.md", "Lookup"):
        yield key, name, pages, clause, digest.strip("`")


def lookup_clauses(archive, requests):
    """Check freshness and retrieve one node ID per requested (key, clause)."""
    env = dict(os.environ, ARDORA_STANDARDS_ROOT=str(archive))
    args = [arg for request in requests for arg in request]
    result = subprocess.run([LOOKUP, "check-clauses", *args], env=env, capture_output=True, text=True)
    if result.returncode == 2:
        # Older helpers and processors return usage status 2 for an unknown command.
        # Each individual lookup still validates its own source and index.
        nodes = []
        for key, clause in requests:
            output = subprocess.check_output([LOOKUP, key, "get", "clause", clause], env=env, text=True)
            node, separator, _ = output.partition(" ")
            if not separator:
                raise ValueError(f"{key}: malformed clause response")
            nodes.append(node)
        return nodes
    sys.stderr.write(result.stderr)
    result.check_returncode()
    nodes = result.stdout.splitlines()
    if len(nodes) != len(requests):
        raise ValueError(f"expected {len(requests)} clause results, received {len(nodes)}")
    return nodes


def organization(name):
    """Return the archive organization for a pinned source filename."""
    if name == "754-2019.pdf":
        return "ieee"
    if name.startswith("rfc"):
        return "ietf"
    if name.startswith("itu-"):
        return "itu"
    if name.startswith("imo-"):
        return "imo"
    if name.startswith("ANEP-"):
        return "nato"
    raise ValueError(f"unknown archive source: {name}")


def document_id(key, name):
    return {"janus": "anep-87-a-v2", "ieee754": "ieee754-2019"}.get(key, Path(name).stem)


def index_directory(archive, key, name):
    folder = "janus" if key == "janus" else document_id(key, name)
    return archive / "processed" / organization(name) / folder


def check_index(archive, key, name, pages, clause, digest, node):
    # Check the returned edition, clause, coverage and database independently.
    identifier = document_id(key, name)
    if node != f"{identifier}:clause:{clause}":
        raise ValueError(f"{key}: wrong document or clause")
    index = index_directory(archive, key, name)
    document, = json.loads((index / "corpus.json").read_text())["documents"]
    selection = list(range(332, 338)) if key == "rr18" else None
    if (document["document_id"] != identifier or document["source_sha256"] != digest
            or document["pdf_page_count"] != int(pages) or document["extracted_pdf_pages"] != selection):
        raise ValueError(f"{key}: incorrect source or page coverage")
    db = sqlite3.connect((index / "index.sqlite").as_uri() + "?mode=ro", uri=True)
    try:
        if db.execute("PRAGMA integrity_check").fetchall() != [("ok",)] or db.execute("PRAGMA foreign_key_check").fetchall():
            raise ValueError(f"{key}: SQLite integrity failure")
    finally:
        db.close()


def check_index_inventory(archive, standard):
    """Match every canonical corpus to one edition, including contextual sources."""
    expected = {}
    for path in standard.glob("*/*/sources.csv"):
        with path.open(newline="", encoding="utf-8") as stream:
            for row in csv.DictReader(stream):
                manifest = row["manifest"]
                if manifest in expected:
                    raise ValueError(f"{manifest}: duplicate edition pin")
                expected[manifest] = row
    # rglob does not follow the archive's legacy directory symlinks.
    actual = {p.relative_to(archive).as_posix() for p in (archive / "processed").rglob("corpus.json")}
    if actual != expected.keys():
        raise ValueError(f"Unmapped indexes {sorted(actual - expected.keys())}, missing indexes {sorted(expected.keys() - actual)}")
    for manifest, row in expected.items():
        document, = json.loads((archive / manifest).read_text())["documents"]
        if (document["document_id"], document["source_sha256"]) != (row["document_id"], row["source_sha256"]):
            raise ValueError(f"{manifest}: document identity differs from edition pin")
        with (archive / row["source"]).open("rb") as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() != row["source_sha256"]:
                raise ValueError(f"{manifest}: source differs from edition pin")


def check_archive(archive):
    if not LOOKUP.is_file():
        raise ValueError(f"Install the live ardora-standards skill at {LOOKUP.parent.parent}")
    check_index_inventory(archive, EVIDENCE / "standard")
    sources = list(pins())
    for _, name, _, _, digest in sources:
        if hashlib.sha256((archive / "source" / organization(name) / name).read_bytes()).hexdigest() != digest:
            raise ValueError(f"{name}: SHA-256 differs from archive.md")
    indexed = [pin for pin in sources if pin[0] != "—"]
    nodes = lookup_clauses(archive, [(key, clause) for key, _, _, clause, _ in indexed])
    for pin, node in zip(indexed, nodes, strict=True):
        check_index(archive, *pin, node)
    for _, name, *_ in sources:
        print(f"OK {name}")


if __name__ == "__main__":
    archive = Path(os.environ.get("ARDORA_STANDARDS_ROOT", ROOT.parent / "ardora-standards")).resolve()
    try:
        check_archive(archive)
    except (OSError, KeyError, ValueError, sqlite3.Error, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
