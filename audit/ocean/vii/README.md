# Observatory VII · timely evidence from underwater sensors

**Prioritizing anomalous readings produced the largest gain after local
detection.** In eight new simulated years the integrated network warned
on all 2,920 events, up from 2,001 with the local detector alone. It also
raised **164 unmatched warnings**. A separate three-witness replay
eliminated those warnings on this field, delaying ten detections by one
20-minute slot. Test that stricter rule on smaller patches and correlated
false signals before deploying it.

[Programme](../../../plan/pending/maritime-u81-u100.md) ·
[Reproduce](../../../showcases/observatoryvii/README.md) ·
[Offline explorer](../../../showcases/observatoryvii/doc/explorer.html) ·
[Fusion Qtenv video](../../../showcases/observatoryvii/doc/replay/replay.mp4)

## Where the original detector lost events

Across the [original deployments](attribution/README.md), **598 of 795**
misses lacked a timely high measurement from the moving patch. Another
196 lacked an eligible adjacent pair. The last event had no delivered
patch observation. Four scheduled opportunities coincided with sensor
faults. The [event ledger](attribution/lifecycle-events.csv) joins the
sampling decision, energy, access attempts and delivered evidence.
Of 21,850 patch samples, 37 expired locally and 21,813 reached shore.
Successful delivery alone therefore conceals the limiting delay.

Extending the age limit to four hours would have recovered 761 misses on
the existing deliveries, at the price of using older evidence. The main
experiment keeps the original **40-minute witness age** and changes
sampling and service instead.

## Annual validation on new seeds

Each policy faced the same 365 daily events per deployment, 2,048
sensors, 32 vehicles and low harvest on days 80–159. The new seeds
1000–1007 change placements, instrument defects, spikes and link draws.
They retain the same synthetic rules, seasonal forcing and patch shape.

| Measure | P1 local detector | P9 integrated | Target | P9 outcome |
|---|---:|---:|---:|---|
| Event recall | 68.53% | 100% | ≥95% | Met |
| Missed events | 919 | 0 | ≤146 | Met |
| Unmatched warnings | 3 | 164 | ≤10 | Missed |
| Fresh site checks | 96.14% | 99.68% | ≥95% | Met |
| Powerless site checks | 0% | 0% | ≤0.1% | Met |
| Visits per deployment | 4.5 | 0 | ≤4 | Met |
| 95th percentile detection time | 60 min | 20 min | ≤30 min | Met at slot resolution |
| Paired recall half-width | — | 2.22 points | ≤1 point | Missed |

The estimated gain was **31.47 percentage points**, with an approximate
95% paired Student interval of **29.26 to 33.69 points**. The replication
unit is a deployment. There was one fixed look at eight independent seed
pairs, using seven degrees of freedom. The interval quantifies seed
variation in the difference. It excludes uncertainty in the model and
cannot establish perfect detection beyond the simulated observations.
Daily events within a year share conditions. The study stopped at the
planned sample size even though the precision goal was missed.

Time runs from the beginning of the patch to the end of the first
credited slot. Only detected events enter the nearest-rank percentiles.
The annual scheduler evaluates the outgoing queue at minute 15 of each
slot. The 20-minute result cannot establish compliance with a five-minute
emergency deadline. Sensor access, transit and onward delivery are
aggregated within the slot.

P9 delivered 72,375,528 observations and expired 10,089 at the gateway.
P1 delivered 67,032,957 and expired none there. Mean annual sender radio
energy increased from 10.18 to 11.91 kJ per network. P9 added **12,026
satellite service allocations** over eight years. Each allows up to 240
additional records. These are assumed service opportunities and exclude
satellite operating cost. Additional capacity, lower idle demand and
different maintenance rules all contribute to this result.

## What each change contributed on the original seeds

The ten [policy definitions](../../../showcases/observatoryvii/README.md)
build on one another. Each row covers the same original 2,920 events.
P0 and P1 reproduce the archived high-reading file of each year byte
for byte. This set was used for development.

| Policy | Hits | Recall | Unmatched | Fresh | Mean visits | 95th percentile |
|---|---:|---:|---:|---:|---:|---:|
| P0 fixed 17 °C | 970 | 33.22% | 34,165 | 96.21% | 6.50 | 60 min |
| P1 local baseline | 2,125 | 72.77% | 1 | 96.21% | 6.50 | 60 min |
| P2 sentinel | 2,315 | 79.28% | 107 | 96.20% | 10.25 | 40 min |
| P3 neighbor requests | 2,304 | 78.90% | 101 | 96.23% | 10.50 | 40 min |
| P4 collector fusion | 2,304 | 78.90% | 101 | 96.23% | 10.50 | 40 min |
| P5 priority service | 2,875 | 98.46% | 136 | 96.24% | 10.50 | 20 min |
| P6 bearer choice | 2,875 | 98.46% | 136 | 96.22% | 10.50 | 20 min |
| P7 vehicle diversion | 2,875 | 98.46% | 136 | 96.23% | 10.50 | 20 min |
| P8 energy reserve | 2,875 | 98.46% | 136 | 99.52% | 0 | 20 min |
| P9 additional satellite capacity | 2,920 | 100% | 140 | 99.69% | 0 | 20 min |

* Sentinel sensing recovered 190 detections in aggregate. It also
  changed radio and processing costs. Neighbor requests then increased
  traffic and reduced net hits by 11. The [minute controls](sensing.md)
  examine confirmation timing and multiple variables separately.
* P4 recorded 88,924 corroborated readings without a net change in
  detections. P5 gained 571 in aggregate. P5 combines local preemption,
  transmission order, expiration and priority at shore. It does not
  identify the effect of any one queue operation.
* P7 recorded 8,898 diverted vehicle slots. P6 and P7 changed transfers
  without improving aggregate recall. P8 changed map freshness. P9
  added 11,659 satellite allocations to recover the remaining 45 events.

## A third witness

The [follow-up](witnesses.csv) changes only the decision at shore.
After examining six historical P9 years and before reading validation
outcomes, we specified one additional requirement. Two distinct
neighbors of the triggering site must have timely high readings.
They need not be adjacent to each other. Witnesses are selected in site
order before the scorer consults patch truth.

| Set | Two-site unmatched | Three-site unmatched | Events lost | Later detections |
|---|---:|---:|---:|---:|
| Original | 140 | 0 | 0 | 11 |
| New | 164 | 0 | 0 | 10 |

Both sets retained all 2,920 hits each and had a 20-minute 95th
percentile. None of the unmatched two-site warnings were repeats.
Each simulated patch spans 16 sites at once. Isolated 5 °C spikes
rarely produce three simultaneous neighbors. Narrow plumes, missing
neighbors or shared instrument faults could reverse this result. This
exploratory result does not replace the primary two-site score.

## Native checks and their limits

![Thirty-second native delivery by profile](mac/deadlines.svg)

The [126 native runs](mac/README.md) exercise seven access profiles.
TDMA and UWAN each delivered 24 of 24 baseline readings on time. With
a synchronized burst TDMA delivered 33 of 48 on time and UWAN 18 of 48.
All offers remain in the denominator. The six [contact checks](mac/contact.csv)
delivered 24 of 24 readings each with Tone or TDMA over 900 seconds.
Those contacts used two stationary sources and evenly spaced offers.
They establish feasibility in that control only. No native run here
establishes a saturation rate for 64 competing instruments.

* [Channel evidence](channel/README.md) separates 30 moving BELLHOP
  jobs, native propagation fixtures and orientation sensitivities.
  The empirical holdout gate is still blocked by measured data.
* [Vehicle controls](missions/README.md) include localization, rendezvous,
  a lost vehicle and a separate native navigation run. A 300-second
  transit at 1.2 m/s bounds annual local detours. The annual propulsion
  estimate uses 3 J/m plus 12 J when the target changes. This cost is
  recorded separately from sensor energy and does not limit vehicle range.
* [Native gateway evidence](gateway/README.md) follows observation
  identity to shore, including satellite diversity, BP fragmentation and
  reassembly, delivery reports, LTP, TCPCLv4 and integrity protection in
  distinct configurations. A sender's retained copy can expire after the
  receiving application has accepted the observation.

These experiments test particular mechanisms. The annual campaign uses
reduced links, separate collector models and an aggregate queue.
It cannot establish interoperability, published MAC conformance or
field detection performance.

## Energy and service sensitivity

The [180-day energy controls](energy.csv) use seed 900. They include
the entire shortage and 20 days of recovery. The annual generator gives
a normal nominal input of 43 µW, reduced to 7 µW for days 80–159, with
site-specific multipliers and 82% conversion. The poor-input arm scales
both levels by 0.65. Each comparison uses the same event list.

| Policy or intervention | Hits out of 180 | Fresh | Service visits |
|---|---:|---:|---:|
| P1 | 151 | 93.01% | 5 |
| P1 without maintenance | 151 | 93.00% | 0 |
| P1 with poor input | 118 | 72.63% | 85 |
| P9 fixed cadence and background load | 157 | 74.12% | 67 |
| P9 reactive | 180 | 89.91% | 0 |
| P9 VI forecast scheduler | 180 | 93.25% | 0 |
| P9 finite horizon | 180 | 99.64% | 0 |
| P9 neutral schedule | 180 | 94.74% | 0 |
| P9 with reserve | 180 | 99.64% | 0 |
| P9 with reserve and poor input | 180 | 99.64% | 0 |

The fixed P9 schedule produced 6,904,155 powerless site checks. The
reserve schedule and its no-maintenance arm agree because no visits
were triggered. The horizon and reserve schedules also agree here.
The neutral rule budgets recurring duty against harvest. Emergency
work can still draw down stored energy. The forecast assumes today's
input persists. The four-joule reserve applies to projected deficits,
not every individual transmission. The model omits the service vessel's
cost. A single season cannot establish long-term autonomy.

The original 30-day sensitivity runs use seed 899 before the shortage.
Acoustic-only, fixed mixed, lowest-energy, fastest and adaptive service
each detected 30 of 30 events. Lowest energy and fastest rank the
available bearers identically with these settings. The attempt columns
record the final chosen bearer. A failed short-range probe before fallback
still costs energy. The control delivered 745,611 observations. The
combined disruption case delivered 548,264 and detected 15 events.
It removes onward capacity for eight hours a day, interrupts selected
collector contacts, disables half of selected sectors and increases
modeled noise. It cannot isolate one cause of that loss.

## Scale and exposure

| Sites | Collectors | Days | Exposed events | Hits | Shore receipts |
|---:|---:|---:|---:|---:|---:|
| 16 | 1 | 1 | 0 | 0 | 192 |
| 16, targeted exposure | 1 | 1 | 1 | 1 | 243 |
| 128 | 4 | 7 | 3 | 3 | 11,054 |
| 512 | 8 | 90 | 31 | 31 | 559,153 |
| 8,192 | 128 | 365 | 1,460 | 1,460 | 36,198,288 |
| 32,768 | 512 | 365 | 5,840 | 5,840 | 144,762,279 |

Small runs keep the full 32-sector event calendar. The first event
is in sector 13 and cannot be seen from sector 0. Its recall within
the monitored area is undefined. The separate [positive control](exposed/row.csv)
uses a seed chosen for exposure. At regional scale, the first four
or all sixteen independent 2,048-site districts are pooled. The larger
total includes 303 unmatched warnings. These runs test workload
partitioning. They do not model contention between districts, pooled
satellite capacity or a single 32,768-node OMNeT++ topology.

## Evidence and checks

* [Source identities](manifest.json), [per-run outcomes](runs.csv),
  [latency counts](latency.csv) and [summary statistics](summary.json).
  All recorded warning times are in 20-minute bins. The denominator
  for site percentages is sites × 72 × days.
* [Reference trace](trace.csv) and [event calendar](reference-events.csv).
  Only day 100 of seed 900, sector 10, is shown. The trace is for
  illustration and does not enter the statistics.
* [Independent reconstruction](../../../showcases/observatoryvii/analyze.py)
  checks run identities, matched event calendars, queue balances and
  sensor joules. It replays every recorded high receipt to verify each
  first warning time. It does not reconstruct the complete low-reading
  history or validate the field itself.
* [Compact checks](../../../showcases/observatoryvii/check.py) compare
  power, detector, propagation and screening controls. Release and
  debug matched locally for all ten three-day policy summaries, seven
  detector rows and latency histograms. The full campaign ran optimized.
