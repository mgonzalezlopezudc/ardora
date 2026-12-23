#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Embed ARDORA's flat icons in standalone diagrams that use #ardora-NAME."""

import argparse
from pathlib import Path
import re
from xml.etree import ElementTree

ICONS = Path(__file__).resolve().parents[1] / "images/ardora/svg/flat"
SVG = "http://www.w3.org/2000/svg"
ElementTree.register_namespace("", SVG)
BLOCK = re.compile(r'<defs id="ardora-icons">.*?</defs><!-- end ardora-icons -->\n', re.S)


def symbol(name):
    icon = ElementTree.parse(ICONS / f"{name}.svg").getroot()
    view_box = icon.attrib["viewBox"]
    icon.tag = f"{{{SVG}}}symbol"
    icon.attrib = {"id": f"ardora-{name}", "viewBox": view_box}
    # Keep one copy per type, even in a fleet with many instances.
    return "".join(line.strip() for line in ElementTree.tostring(icon, encoding="unicode").splitlines())


def embed(path):
    original = path.read_text(encoding="utf-8")
    source = BLOCK.sub("", original)
    names = sorted(set(re.findall(r'<use\b[^>]*\bhref=["\']#ardora-([\w-]+)["\']', source)))
    if names:
        # SVGs loaded through <img> cannot depend on external icon files.
        # An HTML diagram can reserve its first inline SVG for the symbols.
        end = source.rindex("</svg>") if path.suffix == ".svg" else source.index("</svg>")
        definitions = "\n".join(symbol(name) for name in names)
        source = (source[:end] + '<defs id="ardora-icons">\n' + definitions +
                  '\n</defs><!-- end ardora-icons -->\n' + source[end:])
    if source != original:
        path.write_text(source, encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("figures", nargs="+", type=Path)
    for figure in parser.parse_args().figures:
        embed(figure)
