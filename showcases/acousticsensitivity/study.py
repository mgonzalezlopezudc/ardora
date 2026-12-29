# SPDX-License-Identifier: LGPL-3.0-or-later
"""Fixed matched outage and physical sensitivity panels for two adjacent tiles."""

import argparse
import json
from pathlib import Path
from statistics import fmean
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT))
from showcases.acousticsensitivity.channel import Channel, CHIP_S, MODES, receive
from paired_campaign import campaign, paired_interval, uniform

SITES = (0, 1, 8, 9, 2, 3, 10, 11)
FRAMES = 144
SEEDS = range(4101, 4133)
# Each row adds one impairment to the preceding case. The burst adds 3 dB
# to in-band background over the whole arrival, including any echo tail.
PHYSICAL = {
    "direct": {},
    "burst": {},
    "echo": dict(surface_power=0.5),
    "doppler": dict(surface_power=0.5, radial_mps=1.5),
    "timing": dict(surface_power=0.5, radial_mps=1.5, offset_s=CHIP_S / 8),
}


def metrics(rows):
    """Joint failure rates use all pairs, including frames with zero losses."""
    if len(rows) != FRAMES or any(len(row) != len(SITES) for row in rows):
        raise ValueError("incomplete matched panel")
    return dict(loss=fmean(x for row in rows for x in row),
                both_frames=fmean(a and b for past, now in zip(rows, rows[1:])
                                  for a, b in zip(past, now)),
                same_tile=fmean(row[i] and row[i+1] for row in rows for i in (0, 2, 4, 6)),
                across_tiles=fmean(row[i] and row[i+3] for row in rows for i in (1, 3)),
                whole_tile=fmean(all(row[i:i+4]) for row in rows for i in (0, 4)))


def run(seed):
    outages = {}
    for mode in MODES:
        link = Channel(seed, mode)
        outages[mode] = [[not link(t, i) for i in SITES] for t in range(FRAMES)]
    draws = [[uniform(seed, "receiver", t, i) for i in SITES] for t in range(FRAMES)]
    physical = {}
    for name, options in PHYSICAL.items():
        clear = receive(1000, 0, **options).per
        busy = receive(1000, 0, noise_dbm=-81, **options).per if name != "direct" else clear
        physical[name] = [[draw < (busy if burst else clear) for draw, burst in zip(frame, mask)]
                          for frame, mask in zip(draws, outages["spatiotemporal"])]
    return {name: metrics(rows) for name, rows in (outages | physical).items()}


def summarize(rows):
    if any(set(row) != set(MODES) | set(PHYSICAL) for row in rows):
        raise ValueError("unmatched arms")
    summary = {}
    for panel in (MODES, tuple(PHYSICAL)):
        for i, name in enumerate(panel):
            base = panel[0] if panel == MODES else panel[max(i-1, 0)]
            means = {k: fmean(row[name][k] for row in rows) for k in rows[0][name]}
            delta = {k: paired_interval(row[name][k] - row[base][k] for row in rows)
                     for k in means if name != base}
            summary[name] = dict(rates=means, reference=base, differences=delta)
    return summary


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    design = dict(sites=SITES, frames=FRAMES, outages=MODES, physical=PHYSICAL,
                  loss=0.25, persistence=0.75, distance_m=1000, noise_dbm=[-84, -81])
    rows = campaign(args.output, design, [HERE / "channel.py", HERE / "study.py"], SEEDS, run)
    print(json.dumps(summarize(rows), indent=2, sort_keys=True))
