# Selecting among optical, induction and acoustic links

On the first leg the surveyor can reach the receiver with light. At close
range a magnetic link gives it another option if the beam misses. Farther
away, the acoustic path can still carry the reading. How much time does it
cost to find a working link?

The three readings arrived by **optical transmission in 1.77 ms**,
**magnetic induction in 22.68 ms** and **acoustic transmission in 197.63
ms**. Each delay includes the probes sent for that reading.

![Survey positions, bearer choices and measured delivery times](doc/threebearer.png)

*Figure 1. The three observations are generated at 1, 4 and 7 s.
The comparator makes the same offers and probes the same two preferred
links, but its receiver sensitivities prevent both from succeeding.*

## Physical links and selection

The [survey](threebearer.ini) has three independent subnets and media.
Optical uses the original 1 Mbps link with a 20° cone and a minimum
modeled distance of 5 m. Induction uses the [coaxial loop power model](../acousticchannels/INDUCTION.md)
at 10 kHz carrier frequency, 100 kbps bitrate, 1 W drive power and
100 pW receive sensitivity. Acoustic carries the final fallback at
10 kbps. These are synthetic link settings. In particular the
induction bitrate is an abstract packet timing choice independent
of a real modulation and bandwidth implementation.

```mermaid
flowchart TD
    A["🌊 Observation offer"] --> B["🔦 Probe optical"]
    B --> C{"Matching reply<br/>within 5 ms?"}
    C -->|Yes| O["Send optical observation"]
    C -->|No| D["🧲 Probe induction"]
    D --> E{"Matching reply<br/>within 20 ms?"}
    E -->|Yes| I["Send induction observation"]
    E -->|No| F["🔊 Send acoustic observation"]
```

The sensor is 10 m away and aligned at the first offer. It is
within 2 m of the logger at the second and lies below the optical
model's minimum range. It is about 14.14 m away and 45° off axis
at the third. The close-range induction loop gain exceeds
sensitivity, but at the first and third positions its power falls
below sensitivity.

The [application](../../src/ardora/applications/underwater/UnderwaterProbeApp.cc)
uses the original 8-byte echo token, the active probe's remote
address, port and exclusive deadline. The three destination addresses
are listed in optical, acoustic and induction order for compatibility
with the earlier two-bearer application. Induction is enabled by
setting a positive inductionProbeTimeout and a third destination.
Only one probe is outstanding at a time. Stop and crash operations
cancel the active deadline. The offer interval must allow all the probes.

| Case | Selected subnet sequence | Received observations |
|---|---|---:|
| HybridThree | Optical, induction, acoustic | 3/3 |
| HybridInductionLost | Optical, acoustic, acoustic | 3/3 |
| HybridInductionLate | Optical, acoustic, acoustic | 3/3 |
| HybridInductionStop | Optical | 1/2 offers before stop |
| HybridDark | Acoustic, induction, acoustic | 3/3 |
| HybridAcoustic | Acoustic, acoustic, acoustic | 3/3 |
| HybridOpticalLate | Acoustic, induction, acoustic | 3/3 |
| HybridInductionBoundary | Optical, acoustic, acoustic | 3/3 |
| HybridInductionTick | Optical, induction, acoustic | 3/3 |

At 2 m the reply to the induction probe takes exactly 11.360014 ms, including
travel time. A reply at the deadline is too late. Extending the deadline by
one nanosecond lets the sender use the same reply. A late reply to an optical
probe cannot authorise an induction transmission.

In `HybridInductionStop` the second observation is cancelled before the echo
arrives. Its UDP socket has already closed, so the late reply triggers an ICMP
port-unreachable message.

At the second offer the induction choice reduces delay from
189.53 ms with both probes failing to 22.68 ms. These measurements
benefit from the clear, separate media and ideal coaxial induction
geometry. The selector checks recent bidirectional reachability.
It does not estimate battery energy, retry lost observations, or
reserve the induction or optical channel.

## Verification

All nine configurations passed in release and debug builds.
The checker verifies actual MAC frames on all three interfaces,
echoed bytes, observation sequence numbers and delivery times
from the prescribed trace geometry. Three invalid release cases
rejected a missing induction timeout, negative timeout and an
offer arriving while a previous probe was pending. All 31 earlier
hybrid, reservation and dynamic-tracking configurations also
passed in both builds.

After [building ARDORA](../../README.md#build-ardora), run from the
repository root with fresh output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/threebearer-$mode" --mode "$mode" \
        --pattern 'underwateroptical/threebearer.ini:' --jobs 3 &&
    python3 showcases/underwateroptical/check_threebearer.py "/tmp/threebearer-$mode" || exit 1
done
python3 showcases/underwateroptical/plot_threebearer.py /tmp/threebearer-release
```
