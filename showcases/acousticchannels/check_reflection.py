# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check reflection times from two physical legs and power relative to the direct route."""
import math
from pathlib import Path
import sys

from check_listening import campaign, read as capture


def bounce(horizontal, first, second):
    # Equal incidence and departure angles fix the horizontal split.
    split = horizontal * first / (first + second)
    return math.hypot(split, first) + math.hypot(horizontal - split, second)


DIRECT = math.hypot(300, 50)
SURFACE = bounce(300, 50, 100)
BOTTOM = bounce(300, 200, 150)
CASES = {
    "DirectControl": (DIRECT, 1),
    "SurfaceOnly": (SURFACE, 1),
    "SurfaceQuarter": (SURFACE, 0.25),
    "BottomOnly": (BOTTOM, 1),
    "BottomHalf": (BOTTOM, 0.5),
    "BottomReverse": (bounce(300, 150, 200), 0.5),
    "BottomShift": (BOTTOM, 0.5),
    "SurfaceVertical": (150, 1),
    "SurfaceAbsorbed": (SURFACE, 0),
    "SurfaceStaticDoppler": (SURFACE, 0.25),
}


def verify(root):
    runs = {name: capture(directory) for name, directory in campaign(root, CASES)}
    snir = ("receiver", "minSnir:vector")
    reference = runs["DirectControl"][snir][0][1]
    if not math.isfinite(reference) or reference <= 0:
        raise ValueError("Invalid reference SNIR")
    f2 = 11.52**2
    absorption = 0.11 * f2 / (1 + f2) + 44 * f2 / (4100 + f2) + 0.000275 * f2 + 0.003
    for name, data in runs.items():
        length, retained = CASES[name]
        delay = round(length / 1500 * 1e9)
        sent = [t for t, v in data["transmitter", "transmissionState:vector"] if v == 2]
        starts = [t for t, v in data["receiver", "receptionState:vector"] if v == 3]
        expected = [t + delay for t in sent] if retained else []
        if sent != [10**9, 6 * 10**9, 11 * 10**9] or starts != expected:
            raise ValueError(f"{name} unexpected transmissions or arrivals {sent} -> {starts}")
        if data["sink", "packetLengths:vector"] != [(t + 300_000_000, 204) for t in expected]:
            raise ValueError(f"{name} unexpected delivery time, length or count")
        ratio = retained * (DIRECT / length)**1.5 * 10**(-absorption * (length - DIRECT) / 10000)
        if [t for t, _ in data[snir]] != [t + 300_000_000 for t in expected] or any(
                not math.isclose(value / reference, ratio, rel_tol=1e-10) for _, value in data[snir]):
            raise ValueError(f"{name} unexpected minimum SNIR, expected ratio {ratio}")
        print(name, delay, "ns", len(starts), f"{ratio:.6f}")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
