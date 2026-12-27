#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot every shore arrival in the first 48-site pair from check.py --study."""

import argparse
import csv
from pathlib import Path
import struct

COLD = "#18638c"
WARM = "#b04119"
INK = "#133348"


def arrivals(root, config):
    path = root / f"{config}-48-0" / f"{config}-0-observations.csv"
    with path.open() as stream:
        for record in csv.DictReader(stream):
            if record["kind"] == "received":
                t = float(record["timeSeconds"])
                fields = struct.unpack(">BIQQHBBQd", bytes.fromhex(record["recordHex"]))
                yield t, t - fields[3] / 1e9, fields[-1]


def plot(root):
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 920 420" font-family="DejaVu Sans, sans-serif">',
           '<title>Age at shore for 48 stations, seed 0</title>',
           '<rect width="920" height="420" rx="14" fill="#f6fafc"/>']

    def label(x, y, text, size=14, anchor="start", bold=False, color=INK):
        weight = 700 if bold else 400
        svg.append(f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-size="{size}" '
                   f'font-weight="{weight}" fill="{color}">{text}</text>')

    def point(x, y, warm):
        if warm:
            svg.append(f'<path d="M{x:.2f} {y-7:.2f}l7 7-7 7-7-7z" fill="{WARM}"/>')
        else:
            svg.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="5.8" fill="{COLD}"/>')

    label(26, 34, "Age at shore (s)", 18, bold=True)
    point(525, 28, False)
    label(540, 33, "Below 15 °C")
    point(675, 28, True)
    label(690, 33, "At least 15 °C")
    for offset, config, limit in [(0, "Survey", 35), (450, "Fresh", 15)]:
        data = list(arrivals(root, config))
        x = offset + 62
        label(x, 76, f"{limit} s queue lifetime", 17, bold=True)
        svg.append(f'<rect x="{x}" y="90" width="360" height="80" fill="#fce9df"/>')
        for age in (15, 30, 45, 60):
            y = 350 - 4 * age
            color = "#aa431d" if age == 45 else "#b4cbd7"
            svg.append(f'<path d="M{x} {y}h360" stroke="{color}" stroke-dasharray="4 4"/>')
            label(x-10, y+5, age, anchor="end")
        label(x+9, 134, "Too old for a warning", 14, color="#8e3915")
        for t in (35, 45, 55, 65, 75, 85):
            label(x+7.2*(t-35), 322, t, anchor="middle")
        label(x+180, 346, "Arrival time (s)", anchor="middle")
        for t, age, value in data:
            point(x+7.2*(t-35), 350-4*age, value >= 15)
        eligible = sum(age < 45 and value >= 15 for _, age, value in data)
        label(x, 391, f"{len(data)} received, {eligible} qualify for a warning", 16, bold=True)
    return "\n".join(svg + ["</svg>", ""])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(plot(args.study))
