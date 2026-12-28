# Observatory VIII · Which warnings survive a storm?

**Both links matter.** With an alternative sensor receiver, all 30 events
were detected locally but only 15 reached shore in the 30-day storm
experiment. With just an emergency satellite path, 25 were detected at
both endpoints. Providing both resources delivered 30 of 30. These
are paired synthetic interventions on seed 899. They do not predict
performance during an actual storm.

[Study plan](../../../plan/pending/maritime-u101-u120.md) ·
[Evidence map](coverage.md) ·
[How to reproduce](../../../showcases/observatoryviii/README.md) ·
[Previous study](../vii/README.md) ·
[Offline explorer](../../../showcases/observatoryviii/doc/explorer.html) ·
[Fusion Qtenv video](../../../showcases/observatoryviii/doc/replay/replay.mp4)

## Annual validation

**The strongest result is fewer unmatched warnings.** The two annual
policies differed by one credited event in forty years. A replay of
the same VIII observations with a fixed three-site rule reproduced
every adaptive result. There is no demonstrated gain from relaxing
the quorum in this field.

| Outcome | VII P9 | VIII adaptive |
|---|---:|---:|
| Shore detections / 14,600 events | 14,599 | 14,600 |
| Shore recall | 99.9932% | 100% |
| Unmatched shore warnings | 689 | 0 |
| p95 among shore detections | 20 min | 5 min |
| Fresh site checks | 99.6828% | 99.6828% |
| Powerless checks | 0 | 0 |
| Maintenance visits | 0 | 0 |
| Observations received at shore | 361,875,237 | 361,962,677 |
| Mean annual sensor radio energy per deployment | 11.909 kJ | 11.911 kJ |
| Mean annual sensing energy per deployment | 18.195 kJ | 19.107 kJ |
| Additional ordinary satellite allocations | 59,390 | 59,411 |

The mean paired difference in shore recall was **+0.00685 percentage
points**. The predeclared approximate 95% Student interval runs from
−0.00700 to +0.02070 points. The observed half-width of 0.01385
points meets the precision target. Only one of 40 differences is
nonzero. This is a poor setting for a normal approximation. The
interval includes zero and does not establish a recall improvement.
The independent unit is the paired deployment. Events within a year
share equipment, power and weather.

VIII's p95 was 3 minutes locally, 4 at the gateway and 5 at shore.
Of the 14,600 local detections, 43 took longer than five minutes.
Those figures summarize a model with a fixed three-minute earliest
collection and a reliable one-minute local handoff. The P9 clock
scores at slot end. VIII pays for faster samples, uses sensor flags
instead of P9's separate shore trend and uses minute service, so this
comparison cannot attribute a 15-minute change to any individual
mechanism. The assumed emergency service carried 12,050 high records
even in ordinary years, when scheduled terrestrial gaps could still
occur. Its infrastructure and operating costs are outside these joule
totals. Sensing energy increased by 5.01%.

The five-class ledger contains 44,060 emergency, 654,893 confirmation
and 429,460 anomaly records. All three groups reached shore before
their respective cutoffs or at the deadline. The annual runs ended
with 1,772 routine and 1,034 history records pending. No queue drops
or deadline expirations were observed in the ordinary VIII years.
The local and shore recall, latency, unmatched-warning, map freshness
and precision targets were met for the main comparisons. The disruption
recall target was met only with both backup resources among the four
tested VIII storm cases. It does not imply 95% recall in arbitrary storms.

### One year explains the recall difference

The [post-analysis replay](annual/cooldown.csv) examines seed 2137,
day 122, sector 18. Before the event, sites 1163 and 1172 raised an
unmatched P9 warning. By the time the temperature patch reached the
instruments, only 20 minutes of the 120-minute suppression period had
elapsed. No new warning could be issued while timely witnesses were
available. Keeping every receipt and requiring three sites produced a
warning at +20 minutes. Removing only the early receipt from site 1163
also let the original pair rule detect the patch. That removal is a
diagnostic intervention using knowledge of the outcome.

The same early pair also causes a miss when we apply the pair rule to
VIII arrivals. Here it fires 35 minutes before onset. The triple rule
accepts sites 1177, 1169 and 1170 five minutes after onset. Across all
VIII years the pair replay yields 14,599 hits and 785 unmatched warnings.
Both stricter rules retained all events with zero unmatched warnings.
The adaptive exception never fired. A single paired miss cannot
establish how often this mechanism matters in a different environment.

### Recheck the comparison

The [paired years](annual/pairs.csv), [summary](annual/summary.json)
and [event delays](annual/latencies.csv.gz) cover the complete fixed
sample. Empty delay means missed. Site checks use the same 72 daily
opportunities in each arm. The [reference outcomes](annual/reference.csv),
[updated runs](annual/runs.csv), [class ledger](annual/traffic.csv)
and [endpoint scores](annual/scores.csv) retain disaggregated evidence.
The [control](annual/reference-manifest.json) and
[updated](annual/manifest.json) manifests identify compiled inputs.
The [analysis hashes](annual/analysis.json) identify the generating
scripts. The independent replays check high observations and warning
selection. They do not reconstruct every low reading or validate the
assumed environment.

## Why did the original system miss half of the events?

At 04:00 each model day, the disruption begins. At noon normal service
resumes. Seventeen of the 30 daily patches begin during the disruption.
The original P9 policy detects all 13 other events even in the full
storm. We separated the four changes by running every combination on
the same calendar. The all-on and all-off cases reproduce the complete
VII reference rows, including the hashes of the high readings.

| P9 intervention | Hits for onsets inside the disruption / 17 | Total hits / 30 | Expired at gateway |
|---|---:|---:|---:|
| None | 17 | 30 | 95 |
| Close shore service, including extra satellite capacity | 1 | 14 | 169,594 |
| Remove visits from every fourth collector | 11 | 24 | 92 |
| Disable half the sensors in selected sectors | 17 | 30 | 93 |
| Triple modeled noise | 17 | 30 | 144 |
| All four | 2 | 15 | 109,753 |

An event can still be detected after service resumes if the warning
arrives within 240 minutes of onset. The effects overlap. On day 17
the event begins at slot 34. With
gateway closure alone the event goes undetected. With collection loss
added, it is detected 60 minutes after onset. The gateway-only case delivers no high
reading in sector 26 during the first five frames after onset. With
collection loss added, the first sector flags reach shore in slot 36
after the link reopens. The aggregate comparison cannot identify which
individual queue operation recovered the event. In all four combined
disruptions only the events starting near the end of the blackout
on days 17 and 26 produce in-window hits, both after service returns.

The [sixteen reference rows](storm/reference.csv) and
[480 event outcomes](storm/exposure.csv) encode gateway, collection,
sensor and noise interventions as bits 1, 2, 4 and 8 respectively.
Blank delay means missed. The [compilation record](storm/manifest.json)
identifies the temporary source generated by the four switches.

## How much does each alternative path help?

Each VIII variant uses expedited sampling, five traffic classes and
the adaptive rule. The original outage still blocks all ordinary shore
capacity, including purchases. The alternative receiver has an assumed
12 attempts per sector per frame. The independent backup satellite link
can forward up to four urgent records per service minute. During a full
outage the shore can only use observations it already received.

| Resources in VIII | Local hits | Shore hits | Shore p95 among hits |
|---|---:|---:|---:|
| Normal conditions, both resources | 30 | 30 | 5 min |
| Storm, neither | 25 | 16 | 65 min |
| Storm, acoustic receiver only | 30 | 15 | 45 min |
| Storm, satellite only | 25 | 25 | 6 min |
| Storm, both | 30 | 30 | 7 min |

All denominators are 30. Local p95 is 3 minutes in each arm, conditional
on a detection. The combined rescue delivered all 17 exposed events.
With both resources 506 redundant receipts were suppressed and 943
records used distress capacity. Routine traffic still suffers.
Only 2,979,455 of 4,423,680 site checks were fresh, about 67.35%.
Protecting warnings does not restore normal monitoring coverage.

### A difficult case for corroboration

The [detector records](development/scores.csv) include a two-site rule,
a three-site rule and a rule that permits two persistent sites.
Under normal service all three detect all 30 original events. The pair
rule adds one unmatched shore warning. The other rules add none.
The adaptive exception was never needed in the 13 development runs.
A controlled stationary pair in the regression suite exercises it.

| Field change, ordinary service | Adaptive shore hits / events | Unmatched | Shore p95 |
|---|---:|---:|---:|
| Narrow moving two-site plume | 30 / 30 | 0 | 25 min |
| Irregular patch | 30 / 30 | 0 | 5 min |
| Moving front | 30 / 30 | 0 | 25 min |
| Two simultaneous sectors | 60 / 60 | 0 | 6 min |
| Shared instrument offset | 30 / 30 | 30 | 25 min |
| Slow instrument drift | 30 / 30 | 0 | 5 min |
| Shared interference | 29 / 30 | 60 | 5 min |
| No patch, shared offset | 0 / 0 | 30 | Undefined |

The moving two-site plume can accumulate three witnesses across two
frames. This explains why requiring three sites can still detect it at
the cost of an extra frame. A quiet control with zero patches has no
defined recall. Agreement between nearby instruments cannot by itself
separate a true temperature change from a shared bias.

See the [event delays](development/events.csv),
[queue ledger](development/traffic.csv) and [sensor and service totals](development/runs.csv).
Only the 30-day ordinary shape is used for the development storm target.

## Native packet experiments

The [ten gateway runs](gateway/README.md) followed the original 33
observation bytes. The terrestrial handoff at 64 seconds completed
at the radio, but its bridge failed to deliver the packet. A local
adapter reinjected the held record after a five-second timeout. The
satellite handoff at 70 seconds led to delivery at 96.420669 seconds.
A timely terrestrial confirmation canceled the retry in the control.
The confirmation uses an ideal sink signal. Protected whole-bundle
transfers, convergence-layer restart and TCP fragment reassembly were
tested in distinct configurations.

When 64 sensors offered 128 readings in two synchronized bursts, TDMA
delivered 68 and UWAN delivered 66 within five minutes. R-MAC delivered
none despite complete schedule discovery. The [access comparison](mac/README.md)
covers seven stacks at four sizes. One seed cannot establish a general ranking.

The comparison exposed an R-MAC startup error. The IPv4 interface
could begin discovery while the control frame duration was still zero.
After correcting the order, we [repeated all 18 VII R-MAC runs](rmac-vii.csv).
Delivery, deadline and retry counts were unchanged. In the three moving
runs the mean and maximum receipt delays shifted by at most 43 microseconds.
Radio energy changed by less than 13 microjoules per run. The earlier
[VII archive](../vii/README.md) retains the original results.

## Operations and regional scale

The [fleet study](operations/README.md) completed four of five tasks
under normal conditions and none under combined constraints. The
environment-only control also completed none. Obstruction prevented
dispatch, so the lower energy use reflects work never started.
The loss-only control reassigned the interrupted task. Costs are
illustrative. The [measurement screen](measurements.md) records why
field qualification remains open.

The [regional experiment](region/README.md) offered 32,768 identified
readings through 512 collectors across 16 districts. For seed 101,
23,767 reached isolated backhauls. Interference alone reduced that
to 12,775. With four shared gateways, 9,200 arrived with or without
interference. Saturation hid different losses and queue backlogs.
The comparison also reduces aggregate capacity. It is a reduced
workload with a fixed drain period, separate from the annual runs.
