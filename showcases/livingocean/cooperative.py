# SPDX-License-Identifier: LGPL-3.0-or-later
"""Fixed-depth ranging and distributed mapping pilots on captured buoy traffic."""

import argparse
import json
import math
from pathlib import Path

from check import NS, RECORD, STATIONS, load, require


def observations(path):
    _, _, events = load(path)
    rows = []
    for wire, received in events["ingress0"].items():
        item = RECORD.unpack(wire)
        rows.append((received, item[1], item[3]/NS, item[-1]))
    return rows


def locate(rows, surface_side):
    # Synchronized anchors. First frame only. Subtract the known application-to-air offset.
    ranges = {station: (received - .01 - .25*(station-1) - .1832)*1500
              for received, station, acquired, _ in rows if acquired == 0}
    if (set(ranges) != set(STATIONS) or not surface_side
            or any(not math.isfinite(r) or r < 0 for r in ranges.values())):
        return None
    # Subtract the anchor 1 equation from anchor 3. Anchor 2 is held back as a consistency test.
    x = (ranges[1]**2 - ranges[3]**2 + 400)/40
    height2 = ranges[1]**2 - x*x
    if height2 < 0:
        return None
    height = math.sqrt(height2)
    if abs(math.hypot(x-10, height) - ranges[2]) > 1e-4:
        return None
    return x, height - 150


def keep_newest(cache, source, pair):
    if source not in cache or pair[0] > cache[source][0]:
        cache[source] = pair


def relay(rows, connected):
    # Three caches each see one source stream. Only prior-round state may cross an edge.
    caches = {k: {} for k in STATIONS}
    errors = []
    messages = 0
    for tick in range(41):
        at = tick + .9
        for received, source, acquired, value in rows:
            if at - 1 < received <= at:
                keep_newest(caches[source], source, (acquired, value))
        for k in STATIONS:
            caches[k] = {i: pair for i, pair in caches[k].items() if at - pair[0] < 5}
        for source, (_, value) in caches[1].items():
            errors.append((value - (16 if at >= 10*source else 12))**2)
        if connected:
            after = {k: dict(cache) for k, cache in caches.items()}
            for sender, receiver in ((1, 2), (2, 1), (2, 3), (3, 2)):
                for source, pair in caches[sender].items():
                    messages += 1
                    keep_newest(after[receiver], source, pair)
            caches = after
    return dict(covered=len(errors), uncovered=123-len(errors), offeredCopies=messages,
                rmseC=math.sqrt(sum(errors)/len(errors)) if errors else None)


def evaluate(directory):
    full = observations(directory / "Full")
    point = locate(full, True)
    require(point and math.hypot(*point) < 1e-4, point)
    require(locate(full, False) is None and locate(full[1:], True) is None, "Ambiguous or missing anchor")
    result = {"positionM": point}
    for case in ("Full", "Lost", "Missed", "Collide"):
        rows = observations(directory / case)
        result[case] = [relay(rows, connected) for connected in (False, True)]
    require([r["covered"] for r in result["Full"]] == [41, 120], "Cache delay or reachability")
    require(result["Collide"][1]["rmseC"] is None, "Unobserved cell given zero error")
    require(result["Missed"][0]["covered"] == 5, "Expired station refreshed")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate(args.captures), indent=2))
