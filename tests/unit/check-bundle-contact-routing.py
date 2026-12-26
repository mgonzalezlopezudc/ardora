#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Check the small contact-routing fixture by enumerating simple paths."""

import argparse
import csv
from pathlib import Path


CONTACTS = (
    ("ab", "a", "b", 0, 5, 1, 1),
    ("bd", "b", "d", 3, 6, 1, 1),
    ("ad", "a", "d", 6, 9, 1, 1),
)


def paths(node, at, expiry, seen, first=None):
    if node == "d":
        yield first + (at,)
        return
    for name, origin, target, opened, closed, duration, owlt in CONTACTS:
        start = max(at, opened)
        finish = start + duration
        arrival = finish + owlt
        if origin == node and target not in seen and start < closed and finish <= closed and arrival < expiry:
            yield from paths(target, arrival, expiry, seen | {target}, first or (name, start, finish))


def check():
    fixture = Path(__file__).parent / "data" / "bundle-contact-routing.csv"
    with fixture.open(newline="", encoding="utf-8") as source:
        rows = list(csv.DictReader(source))
    cases = [(int(row["now_s"]), int(row["expiry_s"])) for row in rows]
    if sorted(cases) != [(0, 5), (0, 9), (5, 9), (9, 12)]:
        raise AssertionError(f"Unexpected contact-routing cases: {cases}")
    for row, (now, expiry) in zip(rows, cases):
        candidates = list(paths("a", now, expiry, {"a"}))
        actual = min(candidates, key=lambda route: route[-1]) if candidates else None
        expected = None if row["contact"] == "-" else (
            row["contact"], int(row["start_s"]), int(row["finish_s"]), int(row["arrival_s"])
        )
        if actual != expected:
            raise AssertionError((row, actual, expected))
    print(f"Checked {len(rows)} contact-routing rows")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", required=True)
    parser.parse_args()
    check()
