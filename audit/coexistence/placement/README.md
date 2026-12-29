# Which vessel should report to the satellite?

**Moving the single monitor to the second receiver reduced the predictive
policy's observed losses from 53 to zero.** Mean charged delay rose by
5.481 s per satellite request. The number of monitors stayed the same.

| Reporting receivers at 3.125 W | Terrestrial losses / 3,456 | Satellite expiries / 216 | Mean charged delay |
|---|---:|---:|---:|
| First only | 53 | 3 | 39.105 s |
| Second only | 0 | 1 | 44.587 s |
| Both | 0 | 1 | 45.031 s |

Each row pools 12 access seeds, three transmitter powers and two
reporting conditions under the predictive policy. The first pair
remains 1 km apart. The second pair starts 600 m apart, then separates
by a further 3 m each second. Which receiver is vulnerable depends
on both geometry and transmitter power. These observations cannot
establish protection for a third receiver outside the reporting set.

## Comparing settings before a pass

A strong report from the first receiver says little about the second
receiver as it moves away from its transmitter. Compare both receivers,
only the first and only the second while replaying the same terrestrial
departures. Each pass uses a fixed power of 3.125 or 1.5625 W. The setting
applies to the entire satellite, including control traffic.

The [original experiment](../uncertainty/README.md) defines the four
policies, three terrestrial power profiles, report impairments and the
60 s charge for a failed request. The extension adds 1,152 native runs
to the original 576. Each set of eight settings shares the same access
seed. Six seeds (811–816) determine the choice and six (817–822) test it.
The original study has already reported results for these seeds. They
are a split for evaluating the selection rule, not a new field sample.

For each monitor set, channel condition and transmitter profile, select
the lowest mean charged delay among settings that lost at most zero or
three of the 288 terrestrial messages in the first six passes. Ties
favour lower power. These are exploratory loss budgets. Neither comes
from a standard, and neither guarantees the same result on another pass.

For all three monitor sets, the zero-loss design rule selected the
1.5625 W exclusive link for the 2.7 and 4.5 µW terrestrial profiles.
At 10 µW it chose fixed sharing at 3.125 W. On the six evaluation seeds
the mean fell from 47.194 to **41.149 s**, with no terrestrial losses
among 1,728 messages and no failures among 108 satellite requests per
monitor set. Knowing the power profile is essential to this result.
The selected settings use no reports. The three identical outcomes
repeat the same schedules and should be counted once.

Allowing three losses during selection illustrates the risk of that
choice. With impaired reports from the first receiver only, the selector
switched to predictive sharing in the two weaker profiles. On the
evaluation seeds those profiles lost five and four messages respectively,
each exceeding the design budget. The mean over the six profile and
channel combinations fell to 39.016 s. See the [selected settings](choices.csv),
[holdout comparison](summary.csv) and [individual passes](passes.csv).

## Why a lower power setting can cost every delivery

Across the original four reporting conditions, halving transmit power
reduced terrestrial losses under fixed sharing from 188 to 76 out of
6,912 messages. **All 432 satellite requests then expired.** Exclusive
operation at the same reduced power delivered all 432. These totals
include repetitions of the two constant policies across reporting
conditions, so there are only 36 distinct access and power combinations
per constant policy.

Link 28 uses 100 kHz while the exclusive Link 25 uses 50 kHz. The
[background model](../../../src/ardora/physicallayer/wireless/vdes/VdesBandNoise.cc)
scales noise power with listening bandwidth. Doubling the width therefore
adds about 3 dB of noise at a given received signal level. The
[receiver](../../../src/ardora/physicallayer/wireless/vdes/VdesReceiver.ned)
normally requires a mean signal-to-noise-and-interference ratio of 6 dB.

To isolate that decision, repeat the four policies for seed 811, the
2.7 µW terrestrial profile, ideal reports and both monitors. Change
only the vessel's shared satellite receiver threshold from 6 to 3 dB.
The first shared burst is identical. All three fixed-policy requests
now arrive, while the other three policies retain their event traces.
This identifies the threshold as a cause in this control. Lowering it
would require separate receiver evidence before use in a deployment.

## Two overlapping satellite tracks

At the second receiver, **39 of 864 terrestrial messages** fell below
a 6 dB signal-to-interference ratio in the single-pass calculation.
Adding an equally powered synchronous track increased that count to
68. Offsetting the new bursts by 2.4 s also produced 68, for a different
reason. The added power no longer coincided with the first satellite,
but more messages encountered a burst.

| Track arrangement | Messages overlapping a burst | Below 3 dB | Below 6 dB | Below 9 dB |
|---|---:|---:|---:|---:|
| One satellite at 3.125 W | 87 | 1 | 39 | 68 |
| Two simultaneous, 3.125 W each | 87 | 39 | 68 | 87 |
| Two simultaneous, 1.5625 W each | 87 | 1 | 39 | 68 |
| Second delayed by 2.4 s, 3.125 W each | 153 | 2 | 68 | 119 |

The [calculation](../../../showcases/vdes/feedback/footprint.py)
takes one copy of each fixed-policy burst schedule for 12 seeds and
three profiles. It checks the arrival times and received power at
both dipoles against the native trace. It then displaces a second
track laterally by 100 km, recalculates its slant range and antenna
gain at each transmission, and sums concurrent powers in watts.
The denominator of the ratio is the greatest combined interference
during the terrestrial packet. An arrival exactly at its end is disjoint.

The 3, 6 and 9 dB thresholds show sensitivity to the chosen margin.
The [two-receiver table](footprint.csv) measures exposure. It cannot
predict packet errors or satellite throughput. The second track
replays a schedule without negotiating new grants, and this calculation
omits noise and receiver acquisition. In particular, halving power may
preserve a terrestrial margin while making a satellite transfer unusable.


## Reproduce the comparison

Use an activated release build from the repository root and a new
directory. The first command generates the original 576 runs and
checks both saved tables. The second runs the remaining 1,152 passes
and four diagnostic controls.

~~~bash
source ./setenv
work=$(mktemp -d)
make check-feedback-reference MODE=release OUTPUT="$work/feedback"
make check-placement MODE=release OUTPUT="$work/feedback"
~~~

The [fixture generator](../../../showcases/vdes/feedback/placement.py)
varies the original power and radio list in private copies. The
[checker](../../../showcases/vdes/feedback/compare_placement.py)
matches actual terrestrial transmissions to the original control,
reconstructs the policy decision from received reports, checks each
arrival and accounts for every request. Inspect the event streams in
`far` (second monitor), `half` (reduced power with the original monitor
sets), `half_far` (both changes) and `threshold` (the additional control).
The name `far` identifies the second link, whose separation changes
during the pass.
