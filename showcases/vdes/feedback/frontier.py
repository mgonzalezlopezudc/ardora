#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Render the four measured choices. No interpolated policies are implied."""

import csv
from pathlib import Path
import sys


def render(csv_path):
    with csv_path.open() as stream:
        points = {row["policy"]: row for row in csv.DictReader(stream) if row["coverage"] == "pooled"}
    elements = ['''<svg xmlns="http://www.w3.org/2000/svg" width="840" height="424" viewBox="0 0 840 424"
 font-family="Lato, sans-serif" fill="#103550" role="img" aria-labelledby="title description">
<title id="title">Faster satellite delivery can cost terrestrial messages</title>
<desc id="description">All four policies lie on the pooled empirical frontier. Predictive sharing lost fewer
messages than feedback, but took longer. Exclusive operation preserved every terrestrial message.</desc>
<rect width="840" height="424" fill="#f3f8fc" rx="14"/>
<text x="26" y="34" font-size="21" font-weight="bold">Faster satellite delivery can cost terrestrial messages</text>
<text x="26" y="59" font-size="15">12 paired seeds  ·  95% pointwise bootstrap intervals  ·  Lower is better on both axes</text>
<rect x="20" y="78" width="800" height="328" rx="10" fill="white" stroke="#cfdfeb"/>
<text x="44" y="106" font-size="15" font-weight="bold">Terrestrial messages lost (%)</text>
<text x="434" y="390" font-size="15" font-weight="bold" text-anchor="middle">Satellite delay with a 60 s charge for unsuccessful requests (s)</text>''']
    def x(seconds):
        return 85 + (float(seconds) - 26) * 29

    def y(loss):
        return 337 - float(loss) * 6100

    for value in range(0, 4):
        b = y(value / 100)
        elements.append(f'<path d="M85 {b}H781" stroke="#c7d9e8"/><text x="62" y="{b+5}" font-size="15">{value}</text>')
    for value in range(26, 51, 4):
        a = x(value)
        elements.append(f'<path d="M{a} 124V337" stroke="#e1ebf3"/><text x="{a}" y="359" text-anchor="middle" font-size="15">{value}</text>')
    for key, name, color, dx, dy in [
        ("fixed", "Fixed C", "#a13e0c", 116, 5), ("feedback", "Feedback", "#205da1", -130, -8),
        ("predictive", "Predictive", "#007068", 47, 6), ("exclusive", "Exclusive A", "#3d5165", -29, -17)
    ]:
        row = points[key]
        a, b = x(row["delay_s_mean"]), y(row["loss_mean"])
        lo, hi = x(row["delay_s_lower"]), x(row["delay_s_upper"])
        top, bottom = y(row["loss_upper"]), y(row["loss_lower"])
        elements.append(f'''<g fill="{color}">
<path d="M{lo:.2f} {b:.2f}H{hi:.2f}M{a:.2f} {top:.2f}V{bottom:.2f}" stroke="{color}" stroke-width="2.5"/>
<circle cx="{a:.2f}" cy="{b:.2f}" r="6.5" stroke="white" stroke-width="2"/>
<text x="{a+dx:.2f}" y="{b+dy:.2f}" font-size="16" font-weight="bold">{name}</text></g>''')
    return "\n".join(elements) + "\n</svg>\n"


if __name__ == "__main__":
    path = Path(sys.argv[1])
    path.with_suffix(".svg").write_text(render(path))
