# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check native radio timing by integrating slowness along a sampled arc."""
import math
from pathlib import Path
import sys

from check_listening import campaign, read


# Horizontal range, transmitter depth, receiver depth (m), speed gradient (1/s).
CASES = {
    "StraightGradient": (1000, 200, 200, -0.1),
    "UpwardRay": (1000, 200, 200, -0.1),
    "DownwardRay": (1000, 200, 200, 0.1),
    "UniformRay": (1000, 200, 200, 0),
    "SlantRay": (1000, 200, 400, -0.1),
    "ReverseRay": (1000, 400, 200, -0.1),
    "VerticalRay": (0, 200, 400, -0.1),
}


def reference(name):
    span, start, end, gradient = CASES[name]
    c1, c2 = (1500 + gradient * d for d in (start, end))
    if name == "StraightGradient" or not gradient:
        return span / c1
    if not span:
        return math.log(c2 / c1) / gradient
    # The center lies on the zero-speed line, equidistant from both endpoints.
    h1, h2 = c1 / abs(gradient), c2 / abs(gradient)
    center = (span**2 + h2**2 - h1**2) / (2 * span)
    radius = math.hypot(center, h1)
    first, last = math.atan2(-center, h1), math.atan2(span - center, h2)
    steps = 16384
    angle = (last - first) / steps
    speeds = (abs(gradient) * radius * math.cos(first + (i + 0.5) * angle) for i in range(steps))
    return math.fsum(radius * angle / speed for speed in speeds)


def verify(directory, name):
    data = read(directory)
    sent = [t for t, state in data["transmitter", "transmissionState:vector"] if state == 2]
    received = [t for t, state in data["receiver", "receptionState:vector"] if state == 3]
    delay = round(reference(name) * 1e9)
    if sent != [10**9, 6 * 10**9, 11 * 10**9] or received != [t + delay for t in sent]:
        raise ValueError(f"{name} expected {delay} ns, observed {sent} -> {received}")
    if data["sink", "packetLengths:vector"] != [(t + 300_000_000, 204) for t in received]:
        raise ValueError(f"{name} changed payload count or reception duration")
    print(name, delay, "ns")


if __name__ == "__main__":
    for name, directory in campaign(Path(sys.argv[1]), CASES):
        verify(directory, name)
