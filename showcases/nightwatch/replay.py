#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a self-contained Night Watch replay from the six simulation runs."""

import argparse
import base64
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
IMAGES = HERE.parents[1] / "images"
SCENES = ("pass", "turn", "beam")
OUTPUT = HERE / "night-watch.html"


def data_url(path):
    kind = "svg+xml" if path.suffix == ".svg" else path.suffix[1:]
    return f"data:image/{kind};base64," + base64.b64encode(path.read_bytes()).decode()


def assemble():
    traces = {scene: json.loads((HERE / scene / "trace.json").read_text()) for scene in SCENES}
    art = {scene: data_url(HERE / "art" / f"{scene}.webp") for scene in SCENES}
    for icon in ("satellite", "research_vessel", "ferry", "auv"):
        art[icon] = data_url(IMAGES / "ardora" / "detailed" / f"{icon}_vl.png")
    page = (HERE / "player.html").read_text()
    page = page.replace("@@emblem@@", data_url(IMAGES / "brand" / "ARDORA-emblem.svg"))
    page = page.replace("@@art@@", json.dumps(art))
    page = page.replace("@@traces@@", json.dumps(traces, separators=(",", ":")).replace("<", r"\u003c"))
    return page.replace("@@player@@", (HERE / "player.js").read_text())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare instead of overwriting traces and replay")
    parser.add_argument("--offline", action="store_true", help="use saved traces and skip simulations")
    args = parser.parse_args()
    if not args.offline:
        for scene in SCENES:
            command = [sys.executable, "trace.py"]
            if args.check:
                command.append("--check")
            subprocess.run(command, cwd=HERE / scene, check=True)
    page = assemble()
    if args.check:
        if OUTPUT.read_text() != page:
            sys.exit("Night Watch is stale. Run python3 showcases/nightwatch/replay.py")
        print("Night Watch matches the saved traces, artwork and player.")
    else:
        OUTPUT.write_text(page)
        print(f"Open {OUTPUT}")


if __name__ == "__main__":
    main()
