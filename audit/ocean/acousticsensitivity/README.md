# Acoustic sensitivity and JANUS receiver checks

Neighbor dependence matters even when each site has the same chance
of losing a packet. In the [paired experiment](../../../showcases/acousticsensitivity/study.py)
all four sites in a tile failed together in 0.39% of frames with
independent loss and 25.22% with persistent shared outages. A single
average delivery rate would hide that difference. These results describe
synthetic conditions. [Field qualification](../calibration/janus-field.md)
remains open.

## Keep the opportunities fixed

Each of 32 independent seeds, 4101–4132, supplied 144 frames of eight
offers at two neighboring 2 × 2 tiles. Every arm saw all 36,864 offers.
We counted losses per offer, successive losses per same-site pair of
consecutive frames, simultaneous losses per horizontal neighboring pair
and complete outages per tile-frame. Across the tile boundary the two
pairs were sites 1 and 2 and sites 9 and 10. The denominators include
successful frames. No observations were censored.

| Outage model | Loss | Successive losses | Both within tile | Both across boundary | Entire tile |
|---|---:|---:|---:|---:|---:|
| Independent | 24.78% | 6.20% | 6.14% | 6.36% | 0.39% |
| Temporal | 24.51% | 19.80% | 6.07% | 6.94% | 0.43% |
| Spatial | 24.54% | 5.94% | 24.54% | 5.82% | 24.54% |
| Sector | 24.05% | 5.94% | 24.05% | 24.05% | 24.05% |
| Spatial and temporal | 25.22% | 20.57% | 25.22% | 5.71% | 25.22% |

The marginal loss probability was 25% by construction. The empirical
rates vary because whole tiles or runs of frames can share one draw.
Temporal persistence increased consecutive losses by 13.60 percentage
points (95% interval 12.68 to 14.55) compared with independent loss.
A shared persistent state increased complete outages by 24.83 points
(22.89 to 26.90). A fixed tile boundary protects neighboring sites
across the boundary from common outages. This makes the model useful
for sensitivity tests and limits geographical interpretation. The
[Observatory XI comparison](../xi/README.md) follows these loss patterns
through to shore decisions.

## Replace an outage with a change in power

In the second panel the same persistent tile state raised the in-band
background by 3 dB throughout a reception. The receiver drew once per
site-frame from a separate stream reused across all five arms. Each
row after the direct link retains all preceding effects. The last column
reports change in loss from the row immediately above, in percentage
points. The two panels have different marginal failure probabilities.

| Synthetic 1 km link | Loss | Entire tile | Change and 95% interval |
|---|---:|---:|---:|
| Direct, −84 dBm background | 50.52% | 6.53% | — |
| Add persistent bursts to −81 dBm | 62.91% | 30.14% | +12.39 [11.57, 13.26] |
| Add a surface echo with power coefficient 0.5 | 31.17% | 8.76% | −31.74 [−32.39, −31.12] |
| Add a 1.5 m/s radial Doppler penalty | 55.42% | 27.18% | +24.25 [23.79, 24.75] |
| Add a residual timing error of ⅛ chip | 72.47% | 37.38% | +17.04 [16.41, 17.60] |

The echo improved reception because the model adds delayed powers.
At 1 km the echo extended the frame by just 0.533 ms and increased the
mean linear SNIR from 5.589 to 8.375 in clear conditions. This calculation
cannot predict whether two coherent signals would reinforce or cancel.
The subsequent 11.52 Hz offset and 0.78125 ms timing error reduced the
effective signal level. Their joint effect depends on the assumed
penalties and synthetic error curve.

The [paired intervals](paired.json) use 2,000 percentile bootstrap draws
of whole seed differences. They are pointwise summaries of simulation
variation under a fixed design. They exclude model and environmental
uncertainty. The [manifest](manifest.json) identifies the design, source
digests and interpreter. See the [link equations and reproduction commands](../../../showcases/acousticsensitivity/README.md).

## What the native receiver actually did

The [native network](../../../showcases/acousticsensitivity/JanusLink.ned)
uses JanusPerNode at each endpoint and AcousticPerMedium. Each 600 s
run submitted 100 wanted frames at 6 s intervals, starting at time zero.
The source sensed the channel for 2.2 s before each transmission. A
64-bit version-4 baseline used 32 preamble chips and 144 data chips,
with no wake signal or cargo. There was no warm-up. The fixed background
was 3.981 pW over 4,160 Hz, with energy detection set 3 dB above it.
Using the default −87 dBm threshold with this louder background left
the radio busy at initialization. The [scenario](../../../showcases/acousticsensitivity/omnetpp.ini)
sets −81 dBm explicitly.

| Configuration | Change | Eligible | Failed | Delivered |
|---|---|---:|---:|---:|
| Near | 500 m | 100 | 0 | 100 |
| Direct | 1 km | 100 | 53 | 47 |
| Far | 1.5 km | 100 | 100 | 0 |
| BelowSensitivity | 1 nW instead of 1 µW at 1 km | 0 | 0 | 0 |
| LowerThreshold | Same 1 nW signal, sensitivity lowered to −110 dBm | 100 | 100 | 0 |
| Weak | Second source at 1.6 km, 1 fW | 100 | 53 | 47 |
| Overlap | Same second source, 1 µW | 100 | 100 | 0 |
| Echo | Half-power surface reflection at 1 km | 100 | 19 | 81 |
| Moving | Start at 1.4 km and approach at 1.5 m/s | 100 | 44 | 56 |
| Doppler | Same trajectory, opt-in Doppler penalty | 100 | 61 | 39 |

For the first overlapping pair both radios transmitted at 2.2 s. The
wanted packet reached the receiver at 2.866666667 s and ended at
3.966666667 s. The second started arriving at 3.266666667 s, leaving
0.4 s alone and 0.7 s in interference. Averaging the linear ratios over
these intervals gives 3.13145, just below the 5 dB cutoff. The 1 fW
source reduced the observed ratio from 5.588947565182 to 5.588947557230.
The predicted packet error probability recorded at the radio rose by
1.236 × 10⁻⁹. Neither shift changed any of the 100 decisions.

The two 1 nW configurations both delivered zero frames for different
reasons. The direct link budget gives −106.53 dBm at the receiver,
below its original −90 dBm threshold. The radio recorded an idle state
and no attempts. Lowering only its sensitivity threshold to −110 dBm
allowed all 100 attempts. The first started at 2.866666667 s with a
mean linear SNIR of 0.005589. At that ratio the error table gives
certain failure.

Each build used run 0, seed set 0, with receiver RNG 1 reserved for
error decisions. The checker recomputed every attempted start and end
to the nanosecond and independently replayed the 32-bit MT19937 draws
for interior probabilities. Mean SNIR and recorded probability had to
agree with the calculation to absolute or relative tolerance 1e−12 in
Direct and Weak and 1e−8 elsewhere. The two observed first-packet shifts
had to agree to 2e−12 absolute tolerance. The moving arms consumed
69 and 60 draws because the table endpoints are deterministic. Their
individual draws therefore cease to align. Use the paired offline panel
for effect intervals. The checker also matched radio failures to MAC drops
and application counts. The [seven negative controls](../../../showcases/acousticsensitivity/mutations.py)
were rejected in both modes. They separately substituted Direct values
for Weak SNIR and probability, removed each of three empty measurement
declarations, erased the idle state and suppressed the low-threshold
reception starts. All mutations used temporary copies.

The [summary](native.json), scalar results and ordered vector samples
matched across release and debug, with 1,000 wanted sends and 900
eligible attempts in each mode. The runs used
OMNeT++ 6.5.0, INET `d32fbda9` and an ARDORA working tree based on
`8dcd25c6` with concurrent JANUS and VDES edits. The
[build and input hashes](native-builds.json) identify the actual libraries.
These are verification cases on one seeded stream. The synthetic
stationary-noise table remains an assumption when applied to echoes,
interference or motion. The fully combined timing case runs offline.

## Field evidence

The [Askö import](../calibration/asko-results.json) contains zero
confirmed frames matching both the selected version and duration and
zero eligible pairs. The recorded frames used version 3 and 550.208 ms.
The comparison also lacks whole-frame mean SNIR on every eligible
attempt. Seven local controls, including that exclusion, and the 15
existing calibration tests passed. These checks used the published import
summary and synthetic fixtures. No new field acquisitions were evaluated.

Keep the [held-out Askö delivery comparison](../calibration/README.md)
separate. Applying this JANUS curve to a deployment requires synchronized
transmissions, listening and reception evidence, matched version-4
frames, and independent calibration and holdout groups under the
[existing qualification protocol](../calibration/janus-field.md).
