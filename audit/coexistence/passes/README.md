# Which vessel pays for shared spectrum?

Staggering two satellite services can restore confirmations while leaving
terrestrial vessels worse off. In the two held-out passes with an 18 s
offset, both full-power stations confirmed all 12 requests. Terrestrial
receivers lost 20 of 192 offers. The worst affected vessel lost nine of
its 48 offers. With synchronized service the corresponding counts were
eight confirmations and 19 losses.

| Offset | Full-power confirmations | Terrestrial losses | Worst vessel | Exclusive confirmations | Exclusive losses |
|---:|---:|---:|---:|---:|---:|
| 0 s | 8/12 | 19 | 8 | 12/12 | 0 |
| 18 s | 12/12 | 20 | 9 | 12/12 | 0 |
| 180 s | 12/12 | 11 | 5 | 12/12 | 0 |

Separating the request windows by 180 s leaves the first station's
interference in place. By then the second station sends after the
terrestrial traffic, so loss matches the single-station arm. The two
satellites are still above the horizon. The control separates traffic
in time without requiring the spacecraft to disappear.

## What makes a comparison fair?

Each trial repeats 24 messages on each of four terrestrial links. The
first two receivers can supply reports, one at a time. The other two
are invisible to the controller. Across the 144 orbital policy runs,
the latter lost 94 and 236 messages respectively. Across all four
receivers, every one of the 561 losses overlapped shared-band data.
An overlap alone need not cause a loss. [Per-pass scores](passes.csv)
include exposure counts, each receiver's losses and Jain's index on
receipt counts. A high fleet average can conceal concentrated losses.

The six 6 dB controls had no data bursts in 36 requests. They say
nothing about successful sharing. The policy experiment uses 2 dB to
exercise the data path. Count requests without a data burst separately
from data sent without a receipt and from a receipt without confirmation.
For example, the synchronized split-power arm had four requests without
a burst and eight that sent data but failed to deliver on the holdout.

For each offset the selector first maximizes confirmations, then
minimizes the worst vessel's loss, total loss, mean charged delay and
data energy in that order. A failure costs the full 60 s request window.
Energy integrates transmit power over data bursts, including retries.
It excludes signalling and standby. Only two-station policies compete.
They share at 3.125 W each, share at half power, use an exclusive band,
or predict from the first or second receiver at half power.

Train on the 1,250 km tracks with seeds 811 and 816. Score on the
1,350 km tracks with seeds 817 and 822. The other combinations stay
in the per-pass file as diagnostics. [Held-out scores](heldout.csv)
show exclusive service selected at every offset. At 18 s it costs
56.063 s per request and 89.696 J per pass, compared with 36.863 s
and 44.850 J for full-power sharing. The small test set and prescribed
traffic limit any inference about a different fleet.

## Check the paths and replay the evidence

At simulation second zero the rotating and inertial longitude origins
coincide. A circular orbit reaches its northern extreme at 180 s over
longitude zero. Its partner reaches the southern extreme at 180 s plus
the offset. The peak latitudes are ±6.5° at 1,250 km and ±7° at
1,350 km above a 6,371 km sphere. The equatorial receiver reference
uses the WGS84 semi-major axis of 6,378,137 m. These are synthetic
tracks without a calendar epoch.

The [fixture generator](../../../showcases/vdes/feedback/passes.py)
samples Earth-fixed positions every five seconds using the constellation
generator. The [independent calculation](../../../showcases/vdes/feedback/pass_analysis.py)
starts in a basis at peak latitude, rotates with Earth and interpolates
the same chords. For each burst it checks propagation to all moving
terrestrial receivers, received power at the first two and the orbital
footprint bounds of 1,450 km and 48°. The synchronized linear control
retains the original 1,010 km and 52° settings. These are inputs to the
model's power check. They describe the sampled data transmissions.
[Geometric rise and set](geometry.csv) extend beyond the 480 s run.
The generator must change elevation sign within one millisecond on
each side of the independently calculated crossing at the reference.

The initial experiment reused the linear control's footprint for every
orbit. The lowest observed elevation was 48.628°, below that assumed
52° bound. Repeating all 158 release cases with the corrected bounds
gave identical packet and decision traces. A separate debug check of
the minimum-elevation case on each track (trials 16, 40, 64, 87, 112
and 136) also matched the corrected release traces.

Run the archived comparison from the repository root with Python alone.
It also compares the first eight runs with the matching
[original overlap records](../overlap/README.md).

```sh
python3 -m unittest discover -s showcases/vdes/feedback -p test_pass_analysis.py
```

For new traces, build ARDORA with OMNeT++ 6.5.0 and INET 4.8.0 and
choose a new output directory. The native run retains the complete log
and the extracted events used for the tables.

```sh
source ./setenv
work=$(mktemp -d)
make check-passes MODE=release OUTPUT="$work/passes"
```
