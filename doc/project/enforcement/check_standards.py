"""Offline checks for the selected standards archive and source pins."""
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


def check_source(archive, key, name, pages, clause, digest):
    source = archive / name
    if hashlib.sha256(source.read_bytes()).hexdigest() != digest:
        raise ValueError("SHA-256 differs from archive.md")
    if key == "—":
        return

    # The helper checks the processor version, source and artifact checksums
    # before serving a clause. Also check the edition and selection ourselves.
    env = dict(os.environ, ARDORA_STANDARDS_ROOT=str(archive))
    result = subprocess.run([LOOKUP, key, "get", "clause", clause], env=env,
                            check=True, stdout=subprocess.PIPE, text=True)
    identifier = "anep-87-a-v2" if key == "janus" else source.stem
    if not result.stdout.startswith(f"{identifier}:clause:{clause} "):
        raise ValueError(f"{key}: wrong document or clause")
    index = archive / "processed" / ("janus" if key == "janus" else identifier)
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


if __name__ == "__main__":
    archive = Path(os.environ.get("ARDORA_STANDARDS_ROOT", ROOT.parent / "ardora-standards")).resolve()
    if not LOOKUP.is_file():
        sys.exit(f"Install the live ardora-standards skill at {LOOKUP.parent.parent}")
    for pin in pins():
        try:
            check_source(archive, *pin)
        except (OSError, KeyError, ValueError, sqlite3.Error, subprocess.CalledProcessError) as error:
            sys.exit(f"{pin[1]}: {error}")
        print(f"OK {pin[1]}")
