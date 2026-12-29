#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Measure same-receiver Askö notification spacing from the public modem logs."""

import argparse
from bisect import bisect_left, bisect_right
from collections import Counter
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
from zipfile import ZipFile

ARCHIVE_SHA256 = "89b7f2f24945a40b97e7482f3099cd8c7a7818e4660af2e8ee0ca72030c2b598"
DEPLOYMENTS = {
    "first-run": ("2023-05-08T13:00:00+00:00", 4, 5),
    "second-run": ("2023-05-09T11:00:00+00:00", 24, 5),
}
PREFIX = rb"^(\d{13})\|[^|]+\|org\.arl\.yoda\.Physical/yoda@\d+:run\|"
START = re.compile(PREFIX + rb"RxFrameStartNtf:INFORM\[type:#3 rxTime:(\d+) rxDuration:(\d+) ")
END = re.compile(PREFIX + rb"(RxJanusFrameNtf|BadFrameNtf):INFORM\[type:#3 [^\r\n]*?rxTime:(\d+) ")
OUTCOMES = {b"RxJanusFrameNtf": "decode", b"BadFrameNtf": "bad_frame"}
TICK_TOLERANCE_US = 10
MAX_HOST_SPACING_MS = 2000


def notifications(stream, begin, end):
    starts, completions = [], []
    for line in stream:
        start = START.match(line)
        if start is not None:
            host, tick, duration = map(int, start.groups())
            if begin <= host < end:
                starts.append((tick, host, duration))
        completion = END.match(line)
        if completion is not None:
            host, name, tick = completion.groups()
            if begin <= int(host) < end:
                completions.append((int(tick), int(host), OUTCOMES[name]))
    return starts, completions


def paired(starts, completions):
    """Keep the match only when both events select one another uniquely."""
    starts = sorted(starts)
    ticks = [tick for tick, _, _ in starts]
    candidates = []
    references = Counter()
    for tick, end_host, _ in completions:
        low = bisect_left(ticks, tick - TICK_TOLERANCE_US)
        high = bisect_right(ticks, tick + TICK_TOLERANCE_US)
        possible = [index for index in range(low, high)
                    if 0 <= end_host - starts[index][1] <= MAX_HOST_SPACING_MS]
        candidates.append(possible)
        references.update(possible)
    matches = []
    counts = Counter(starts=len(starts), completions=len(completions), paired=0,
                     completions_without_start=0, ambiguous_completions=0)
    for (tick, end_host, outcome), possible in zip(completions, candidates):
        if not possible:
            counts["completions_without_start"] += 1
        elif len(possible) != 1 or references[possible[0]] != 1:
            counts["ambiguous_completions"] += 1
        else:
            start_tick, start_host, duration = starts[possible[0]]
            counts["paired"] += 1
            matches.append((outcome, duration, end_host - start_host, tick - start_tick))
    counts["starts_without_unique_completion"] = counts["starts"] - counts["paired"]
    return matches, counts


def summarize(matches, counts):
    outcomes = {}
    for outcome in OUTCOMES.values():
        values = sorted(spacing for label, _, spacing, _ in matches if label == outcome)
        if not values:
            raise ValueError(f"missing paired {outcome} notifications")
        # Nearest rank, including the endpoints.
        indices = ((len(values) * percentile + 99) // 100 - 1 for percentile in (1, 50, 95, 99))
        outcomes[outcome] = dict(zip(("p01_ms", "p50_ms", "p95_ms", "p99_ms"),
                                     (values[index] for index in indices)))
        outcomes[outcome].update(count=len(values), min_ms=values[0], max_ms=values[-1])
    return {
        "counts": counts,
        "paired_receiver_reported_duration_us": Counter(duration for _, duration, _, _ in matches),
        "paired_local_start_counter_difference_us": Counter(delta for _, _, _, delta in matches),
        "host_notification_spacing": outcomes,
    }


def audit(path):
    with path.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != ARCHIVE_SHA256:
            raise ValueError("Askö archive differs from the pinned download")
    results = {}
    with ZipFile(path) as archive:
        for deployment, (date, hours, nodes) in DEPLOYMENTS.items():
            begin = int(datetime.fromisoformat(date).timestamp() * 1000)
            end = begin + hours * 3_600_000
            matches, counts = [], Counter()
            for node in range(1, nodes + 1):
                member = f"Askö Field Experiment Data 2023-05/Raw logs/node-{node}-{deployment}.txt"
                with archive.open(member) as stream:
                    pairs, tally = paired(*notifications(stream, begin, end))
                matches.extend(pairs)
                counts.update(tally)
            results[deployment] = summarize(matches, counts)
    return {"asko_archive_sha256": ARCHIVE_SHA256, "tick_tolerance_us": TICK_TOLERANCE_US,
            "max_host_spacing_ms": MAX_HOST_SPACING_MS, "deployments": results}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    print(json.dumps(audit(args.archive), indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    main()
