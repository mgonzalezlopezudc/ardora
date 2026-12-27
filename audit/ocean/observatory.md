# Does an earlier expiry help a coastal warning?

For the simulated front and surface service, **expire the first survey before
offload if the priority is warning at 12 or 48 stations**. With the longer
queue lifetime the operator received observations in every run yet never
issued a warning at those sizes. With only three stations, keep both surveys
if archiving matters more than a roughly ten-second gain in warning time.

See the [packet walkthrough and launch commands](../../showcases/autonomousobservatory/README.md),
[twelve controls](observatory/controls.csv), [48 runs](observatory/trials.csv) and
[paired differences](observatory/comparison.csv).

## Design

The experiment compares a 35 s vehicle queue lifetime (`Survey`) with 15 s
(`Fresh`) at 3, 12 and 48 stations. The first survey precedes the front.
Expiring that survey aboard the vehicle may protect the warning under VDE
congestion but also removes records that could contribute to delivery.

Each site produces two 41-byte reports six seconds apart. Site index *i*
starts at 15 s + 40 ms × *i* plus a uniform integer offset from 0 to 37,999 µs.
A Python generator seeded 0 through 7 supplies one schedule per size and seed.
The simulator uses the matching seed set and run 0. Positions are spaced by
0.1 m in x, so the aperture grows with station count. This scales offered
traffic and array extent together. It does not isolate a change in density.
The clock, link settings, sampling interval and 90 s horizon remain fixed.
There is no warm-up exclusion. Runs share the early portion of the schedule
across sizes. We compare policies within size only.

Each pair must match both the offered record bytes and the ordered records
collected by the vehicle, including source, sequence, acquisition time and
value. All 24 pairs matched. Initially the study set each start time separately
and shadowed the wildcard default, causing unused-entry warnings. A single
indexed expression removed the warnings. The two methods gave identical
paired estimates. An attempted wildcard fallback applied the final time to
all sites and was rejected before pooling.

## Results

| Sites | Lifetime | Warnings | Delivery | Mean age at shore | Site coverage | Map RMSE | J per useful record |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 3 | 35 s | 8/8 | 83.3% | 25.61 s | 83.3% | 0.82 °C | 18.41 |
| 3 | 15 s | 8/8 | 41.7% | 17.72 s | 83.3% | 0.82 °C | 36.82 |
| 12 | 35 s | 0/8 | 46.9% | 41.03 s | 81.2% | 3.74 °C | 11.74 |
| 12 | 15 s | 8/8 | 44.3% | 34.44 s | 88.5% | 1.25 °C | 9.43 |
| 48 | 35 s | 0/8 | 11.6% | 40.90 s | 21.1% | 3.95 °C | 11.87 |
| 48 | 15 s | 8/8 | 12.0% | 36.09 s | 24.0% | 3.49 °C | 9.51 |

We compute a metric per run and give each seed equal weight. Delivery divides
unique shore arrivals by twice the station count. Age uses all delivered
records, including late arrivals. Coverage counts sites with at least one
arrival. The map uses the latest acquisition for each site, retaining the
known pre-event 12 °C baseline where there is no report. Root mean squared
error (RMSE) is over all sites against 16 °C at 90 s. It includes probe lag,
missing sites and old readings. The separate [distributed reconstruction
trial](../../showcases/cooperativesensing/README.md) interpolates at unsensed
positions. No interpolation is used in this map.

A useful record here is a unique arrival younger than 45 s, whether warm or
cold. Joules include all vehicle loads through the horizon and sensor
acquisitions, excluding other nodes' radios, surface service and charging losses.
Transfer losses are reported separately. The first new reading of at least
15 °C younger than the warning limit triggers one warning. Detection time starts
at the first physical crossing at 18 s and ends at the coastal decision.
The 15 s policy averaged 17.59 s to detection for each size. The longer
policy took 27.37 s at three stations. At both larger sizes it never detected
the event within the window, so there is no paired latency difference.

The CSV reports 15 s minus 35 s. Its continuous paired differences use
two-sided 95% Student t intervals with seven degrees of freedom for eight
complete pairs. At 12 stations the RMSE change was −2.49 ± 0.45 °C.
At 48 stations delivery changed by +0.39 ± 1.03 percentage points.
The latter interval spans zero. Binary warnings are counts and proportions,
without a t interval. A missed event contributes to the denominator for
warnings and has no conditional latency. These small exploratory comparisons
make no correction for multiple metrics and do not estimate open-ocean
reliability. A different event time could expire a useful warning.

## Where did the records go?

For 48 stations and seed 0, the vehicle collected 88 of 96 records in
both runs. With a 35 s lifetime the vessel received all 88, expired 39
and submitted 49. With 15 s it received 44, expired 16 and submitted 28.
Shore received 13 records in either case. Only the second set triggered
the warning. The vehicle's age filter changed which observations reached
the slower surface queue.

![All 26 arrivals by age and temperature](../../showcases/autonomousobservatory/doc/priority.svg)

To redraw this figure run `python3 audit/ocean/observatory/plot.py /tmp/observatory-release priority.svg`
after the release study. The red diamonds represent temperatures at or above
the threshold. Only those below the shaded area qualify.

Six runs had more shore arrivals than successful vessel completions.
For example, with 48 stations, seed 7 and 35 s, the vessel accepted 92,
expired 47 and submitted 45. It recorded 10 successes and 35 failures.
The base handed off 13 records and the shore sink accepted all 13.
A failed local confirmation alone cannot establish that the receiver
missed the data. The checker balances the vessel separately and counts
delivery at shore. It also checks the exact warning bytes at the sentinel.

## Controls and reproducibility

Regular sampling without jitter delivered six records and one warning.
A missing clock fit and a short charge each prevented offload. A tighter
alarm deadline alone suppressed the warning. The seven charging operating
points include a power-limited refusal. The 150 s standby control crossed
the 8 J reserve at 137.573 s after simulation start. The
[energy calculation and experimental source](../../showcases/autonomousobservatory/README.md#charging-and-endurance)
explain why this does not generalize to a fleet endurance prediction.

The study used OMNeT++ 6.5.0 with nanosecond resolution and stock INET
`d32fbda99f`, on the ARDORA worktree over `d8d0d3d7`. The release library
SHA-256 was `a3824ff0e211365b8a3a4aab1318a9ed60c361ecce723a505e69863a055750ce`.
Run the [ocean checks](../../tests/maritime/README.md#underwater-programme)
for build identities and the two-mode controls. Use the study command for
the extra 48 runs. The measured channel files are separate inputs to the
[physical checks](physical.md). Neither those files nor the fitted waveform
curve drives this scenario.

## Verification record

Both builds were checked under the same build lock. The study inputs
are the `Survey` and `Fresh` configurations, run 0, with the station count,
recorder list, seed and indexed start expression supplied by the checker.
The paired result files exclude machine paths and dates. The independent
review identified three reasons to inspect more than final delivery counts.

* A vehicle can receive records after mission refusal. The clock and return
  gates apply to offload, and every record must either leave in order or expire.
* A successful vessel completion and a shore arrival are different events.
  The terminal capture also checks the actual warning payload.
* Conditional latency has no paired estimate if one policy never warns.
  The table reports sample counts for each arm separately.

The release study was repeated with the fully qualified network name,
explicit run and seed checks, and an ordered per-record queue check. All
three CSV files matched. Twelve debug controls matched the release controls.
Independent mutations of a sentinel payload, the retained survey epoch,
the seed, a sender confirmation and a base handoff were each rejected.

Implementation assignments used `gpt-6.1-terra` at high effort. The
independent observatory review used `gpt-6.3-astra` at medium effort.
The review covered the integrated scenario, checker and evidence. It
did not certify the underlying protocols or field equipment.
