# Two satellites above the same terrestrial links

**Adding the second full-power downlink cost ten more terrestrial packets
in 864 transmissions.** Dividing the original 3.125 W equally between
the two satellites restored the single-transmitter loss count while
confirming twice as many satellite requests. This result depends on the
satellite receiver threshold. At the default 6 dB threshold the eight
diagnostic runs produced no satellite data bursts at all.

## Follow one packet through the comparison

Two terrestrial senders each offer 24 short messages over a 330 s pass.
The first pair stays 1 km apart. The second separates from 600 m at
3 m/s. Both use a shared 100 kHz channel centred at 161.8375 MHz.
For each packet, the replay matches the original payload identifier
and predicted propagation delay to the receiver's arrival interval.
It then checks the actual application receipts. Every missing packet
overlapped a satellite data burst in that band. Many other overlaps
still delivered, so counting overlaps alone would overstate losses.

Each satellite requests three 900-byte transfers to its own ship.
The stations follow mirrored linear tracks in Earth-centred coordinates.
They start 740 km north and south of the equatorial plane and move
towards it at 300 m/s, 975 km above the local tangent plane. The two
service ships start below their respective satellites. Both satellite
control planes are present throughout, even in the single-data-source
control. At each terrestrial receiver the probe records both transmitters
separately, with their actual data bands, arrival times and received
powers. These are native radio transmissions and receptions in one
shared medium. The tracks impose simultaneous arrivals by design and
do not represent an orbital population.

## Results on unused access seeds

| Policy | Terrestrial losses / 864 | Satellite confirmations | Mean time to confirmation | Mean data RF energy per pass |
|---|---:|---:|---:|---:|
| One data source, fixed sharing | 24 | 54/54 | 36.262 s | 22.425 J |
| Two, full power each | 34 | 108/108 | 36.262 s | 44.850 J |
| Two, half power each | 24 | 108/108 | 36.262 s | 22.425 J |
| Two, exclusive band | 0 | 108/108 | 55.462 s | 89.696 J |
| Predictive, first receiver, full power | 26 | 108/108 | 42.662 s | 59.799 J |
| Predictive, second receiver, full power | 4 | 108/108 | 51.195 s | 79.731 J |
| Predictive, first receiver, half power | 20 | 108/108 | 42.662 s | 29.899 J |
| Predictive, second receiver, half power | 0 | 108/108 | 51.195 s | 39.865 J |
| Selected before the pass | 0 | 108/108 | 51.195 s | 39.865 J |

Each row pools three second-link power settings and six access seeds.
The change in losses from one to two full-power sources was 2, 2, 2,
1, 3 and 0 packets respectively across seeds 817–822. All 34 losses
fell on the second link. Jain's fairness index for the two aggregate
receipt counts is still 0.9983. Reporting this index alone would hide
which vessel bore the cost. The energy calculation sums transmitted
power times data-burst duration, excluding control, reception and
electrical conversion losses.

For each second-link setting, rank the four predictive choices on
seeds 811–816 by fewer terrestrial losses, more confirmations, shorter
mean delay and then lower data RF energy. Charge an unconfirmed request
its full 60 s lifetime. Break exact ties alphabetically. The resulting
[choices](selected.csv) use half power throughout and monitor the
second receiver at 2.7 and 4.5 µW and the first at 10 µW. Selection
requires knowledge of the link class before transmission and tied
the fixed second-monitor half-power choice on the test set. Only the
shared-band decision adapts to fresh reports during a pass. The six
test seeds reuse the original study's traffic, limiting generalization
to new geometries or deployment conditions.

## Why the threshold matters

The experiment sets the satellite radio receivers to 2 dB to exercise
capture of the nearer transmitter in this symmetric geometry. The
terrestrial receivers retain their normal thresholds. Repeating the
first eight cases at 6 dB left the same terrestrial departures and
all 384 receipts, but no satellite data reached the air and none of
45 requests succeeded. Apparent terrestrial protection in that control
comes with complete loss of satellite service. The 2 dB setting is
a sensitivity choice and leaves production defaults unchanged.

## Reproduce the comparisons

From a built checkout, run the [native fixture](../../../showcases/vdes/feedback/Overlap.test)
or replay the [recorded events](trace.events.gz) offline. Compare
[all passes](passes.csv) before reading the [holdout totals](holdout.csv).

```sh
source ./setenv
work=$(mktemp -d)
make check-overlap MODE=release OUTPUT="$work/overlap"
python3 -m unittest discover -s showcases/vdes/feedback -p test_overlap.py
```

To repeat the [threshold control](threshold.events.gz), use a temporary
fixture next to the original to preserve the relative include paths.

```sh
(
    set -e
    dir=showcases/vdes/feedback
    f=$(mktemp "$dir/ThresholdXXXXXX.test")
    trap 'rm -f "$f"' EXIT
    sed -e 's/0\.\.287/0..7/' -e 's/total 288, successful 288/total 8, successful 8/' \
        -e 's/snirThreshold = 2dB/snirThreshold = 6dB/' "$dir/Overlap.test" > "$f"
    OVERLAP_LOG="$work/control.log" MODE=release tests/run-test "$f"
    grep '^Feedback ' "$work/control.log" > "$work/control.events"
    gzip -dc audit/coexistence/overlap/threshold.events.gz | cmp - "$work/control.events"
)
```
