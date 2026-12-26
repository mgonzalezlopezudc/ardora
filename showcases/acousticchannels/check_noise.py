# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare minimum SNIR at equal-range receivers against the ambient run."""
import math
from pathlib import Path
import sys

from check_listening import campaign, read


# Expected total noise divided by ambient at west and east, outside the pulse.
CASES = {
    "NoiseAmbient": (1, 1),
    "NoiseZero": (1, 1),
    "NoiseLocal": (1.8, 5),
    "NoiseDepth": (5 / 3, 3),
    "NoisePair": (5.8, 5.8),
    "NoisePulse": (1.8, 5),
}


def capture(directory):
    data = read(directory)
    ends = [1_366_666_667, 6_366_666_667, 11_366_666_667]
    for sink in ("sink", "secondSink"):
        if data[sink, "packetLengths:vector"] != [(t, 204) for t in ends]:
            raise ValueError(f"{directory} wrong deliveries at {sink}")
    stations = [data[node, "minSnir:vector"] for node in ("receiver", "thirdRadio")]
    if any([time for time, _ in rows] != ends for rows in stations):
        raise ValueError(f"{directory} unexpected SNIR sample times")
    return stations


def verify(root):
    runs = {name: capture(directory) for name, directory in campaign(root, CASES)}
    ambient = runs["NoiseAmbient"][0][0][1]
    if not math.isfinite(ambient) or ambient <= 0:
        raise ValueError("Expected finite positive ambient SNIR")
    for name, stations in runs.items():
        for rows, factor in zip(stations, CASES[name]):
            for i, (time, value) in enumerate(rows):
                expected = factor * (3 if name == "NoisePulse" and i == 1 else 1)
                if not math.isclose(value * expected, ambient, rel_tol=1e-10):
                    raise ValueError(f"{name} at {time} expected noise factor {expected}, got SNIR {value}")
        print(name, [[round(ambient / value, 4) for _, value in rows] for rows in stations])


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
