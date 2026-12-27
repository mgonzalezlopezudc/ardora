# Observatory VI — a year with scarce power

**Power management preserved coverage during the shortage. The fixed
17 °C alarm still missed most events.** Across eight paired deployments
the managed acoustic policy detected 269 more events than the fixed
acoustic policy. Adding optical and magnetic service recovered one
additional event in aggregate. Its effect on detection remains unresolved.

[Plan](../../../plan/pending/maritime-u71-u80.md) ·
[Reproduction guide](../../../showcases/observatoryvi/README.md) ·
[Explorer](../../../showcases/observatoryvi/doc/explorer.html) ·
[Qtenv replay](../../../showcases/observatoryvi/doc/replay/README.md)

The [adaptive alarm comparison](detection/README.md) replays the same
2,920 events with local and sector temperature baselines.

## 24 deployments and 8 paired blocks

Each policy faced the same 2,920 moving patches across seeds 900–907,
with 365 events per seed. The denominator for annual coverage and
power loss is 2,048 sites × 72 slots × 365 days per deployment. Energy is
the mean sender radio demand per deployment. An unmatched warning is
any warning that did not score a new event under the attribution rule.

| Policy | Hits | Recall | Unmatched warnings | Fresh sites | Powerless site checks | Radio energy |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| P0 fixed acoustic | 700 | 23.97% | 25,471 | 86.96% | 12.87% | 9.65 kJ |
| P1 managed acoustic | 969 | 33.18% | 34,183 | 96.21% | 0% | 10.43 kJ |
| P2 managed mixed | 970 | 33.22% | 34,165 | 96.21% | 0% | 10.18 kJ |

The [paired intervals](inference.json) reached the two-percentage-point
half-width target at the first planned look. P1 minus P0 was **+9.21
percentage points** with interval [+7.74, +10.68]. P2 minus P1 was
**+0.03 points** with interval [−0.26, +0.33]. The Student intervals
allocate 0.05 across two contrasts and three potential looks using
Bonferroni. With eight seeds and discrete differences, coverage is
approximate. The random unit is a deployment. Daily values are correlated.
Uncertainty in the model assumptions is outside these intervals.

## What changed during the shortage?

On days 80–159 the normal input fell from 43 to 7 µW before site
multipliers and conversion. Fixed instruments were without power for
58.33% of checks during those days. Their map was 42.52% fresh. Both
managed policies kept every sensor powered and averaged 84.34% fresh.
All three policies finished with every instrument online. Measuring
only the end state would hide the prolonged P0 outages.

P1 and P2 combine reduced background load, adaptive sampling and
predictive maintenance. Across eight years of simulated exposure, P1
used 53 visits and P2 used 52, adding on average 73.57 and 72.16 J per
deployment respectively. These inputs count in the energy balance.
The design cannot distinguish the effects of scheduling and maintenance
or estimate the cost of operating a maintenance vessel.

The P2 collectors received 64,337,175 acoustic, 2,517,629 optical and
195,181 magnetic reports. Failed short-range attempts consumed 79.92 J
across the eight runs. Of the shore deliveries, 60,579,920 used the
VDES service and 6,469,448 used the satellite service. Queued records
remain pending at the cutoff. The controlled backhaul tests exercise
expiry and overflow, neither of which occurred in P2 during the study.

## Why the alarm failed

The [post-study threshold diagnostic](threshold.csv) evaluates the same
temperature field at every site and tick before power, sampling, packet
loss or queue constraints. Of 2,920 events, **1,341 had no affected
reading at or above 17 °C**. No transport improvement can make the
existing rule recognize those events. This leaves an upper bound of
54.08% recall even before requiring a corroborating neighbour.

All 640 events during the shortage had at least one potential witness.
The same period also produced 3,844,288 high site readings outside the
patch. Shared warm conditions can push adjacent instruments above a
fixed threshold together. P2 raised 24,241 warnings during those days
and detected 465 events. Across days 160–364, 1,307 of 1,640 patches
had no possible witness. These diagnostics describe exposure to the
threshold. They cannot isolate the individual effects of drift, weather
and biofouling. A useful next test would compare a local seasonal
baseline with the fixed threshold under exactly these same inputs.

## Native controls and evidence boundaries

Each [packet profile](native.csv) delivered and acknowledged six of six
readings. Maximum native offer-to-application-ACK times were 37.129 s
for tone contention, 126.092 s for distance-aware reservation and 79.032 s
for Slotted FAMA. The V approximation delivered six per profile with
maximum offer-to-reception times of 100.785, 100.706 and 104.220 s.
The approximation omits ACKs and separates pairs into independent
windows. These endpoints and contention histories differ. Six successes
cannot establish timing equivalence or validate extrapolation to a fleet.

The annual model sets an acoustic admission limit from the tone control
and computes success from a synthetic link budget. It runs neither
full native radio exchanges nor the BPv7 agent on each annual observation.
The BPv7 test verifies a published-in-repository fixture, 32-byte payload
round trip, CRC rejection and lifetime. The tone and distance profiles
implement selected mechanisms. Published T-Lohi and DACAP conformance
and equipment interoperability remain unverified.

The [environment record](../../../showcases/observatoryvi/ENVIRONMENT.md)
distinguishes the local BELLHOP executable from the previously qualified
build. Three synthetic solver snapshots and 30 moving replay records
cannot replace measured attempts. The [empirical gate](../../../showcases/observatoryiv/CALIBRATION.md)
remains blocked with at most 32 candidate holdout groups overall against
at least 240 per bin. No field-calibrated modem profile was fitted.

## Reproduction evidence

The [manifest](manifest.json) records the source inventory, input
digests, compiler, access cap and planned looks. Simulations and scoring
took 33.14 seconds initially and 65.36 seconds after the debug-only
header lookup fix, each with five workers and excluding compilation and
native checks. Every run summary, output digest and paired estimate
matched. The manifest identifies the corrected runner. The independent Python scorer reconstructed hits and warnings
for all 24 cases and freshness for P2 seed 900 from 8,393,733 receipts.
The [hashes](hashes.json) cover every generated CSV in the per-run
directories. Local release and debug controls, short summaries and native
results agreed byte for byte.

Use [runs.csv](runs.csv) for deployment summaries, [blocks.csv](blocks.csv)
for all daily outcomes and [daily.csv](daily.csv) for the reference seed.
The [controls](checks.txt) and archive tests include degraded power, link
failure, expiry, site identity and independent interval checks. The
[trace](track.csv) covers day 100 for eight sites per sector. It is
a selected replay and does not enter the interval estimates.
