# Which path can deliver a reading before it expires?

A reading taken at 63 s reaches the buoy at 63.5536 s after an
underwater relay. All three surface services can accept the record at
64 s. The vessel can collect it at 72 s but cannot reach shore until
98 s. The native experiment tests what the gateway knows at handoff
and which observations actually reach the application.

## Experimental design

Use the [native controls](controls.json) to measure separate terrestrial,
satellite and vessel service delays and verify the observation bytes at
both sinks. Close the last contact beyond the deadline, then repeat
with a plan that gives the sender advance knowledge. Compare first
submissions, relayed submissions and final receipts separately.

The second experiment holds these service delays fixed over 48 synthetic
deployments, seeds 13001–13048. Each deployment alternates two buoys in
144 isolated two-minute epochs. Every fourth observation has an eight-second
deadline, the rest have 50 seconds. Freeze both an ample energy allowance
and a constrained one before comparing routes. Use the same contact draws,
packet identities, channel variates and deadlines for every policy.
The primary endpoint is the number of timely receipts per deployment.
Report urgent deliveries and operation costs separately. Resample whole
deployment differences against fastest feasible service. Do not select
a winner on mean delay among survivors.

## The extra acoustic transmission fits in the wait for service

The [nine controls](../../../showcases/contactstudy/README.md) use the
same source ID 42, sequence zero, ten payload bytes and 23 header bytes.
The 300 m path takes 200 ms to propagate. Each acoustic transmission
adds 176.8 ms. In both runs the report reaches the buoy before its 64 s service
opportunity, so the extra transmission shortens the queue wait from
623.2 to 446.4 ms. Both terrestrial cases reach shore at 64.052508 s.

| Native comparison | Buoy handoff at 64 s | Vessel forwards | Shore time |
|---|---|---:|---:|
| AcousticDirect, RelayTer | terrestrial VDE | 0 | 64.052508 s |
| RelaySat | satellite VDE | 0 | 96.420669 s |
| Collect, Plan | BPv7 | 1 | 98.000012 s |
| Miss | BPv7 | 0 | no receipt |
| PlanMiss | BPv7 | 0 | no receipt |
| Routine | BPv7 | 1 | 98.000012 s |
| Urgent | terrestrial VDE | 0 | 64.052508 s |

With a 50 s lifetime the reading expires at 113 s. When the second
contact opens at 115 s, static forwarding still puts a copy on the
vessel. Planned forwarding avoids that transmission. In both cases
the buoy receives a successful local admission response. Under the
energy preference the original 50 s budget permits the vessel route,
while an 8 s deadline leaves only terrestrial VDE.

## When conserving energy changes the route

Each buoy offers 72 readings. On average, the direct paths of 750
and 1,100 m lose 51.79 readings per deployment before routing starts.
Halving each distance moves all four shorter links into the
zero-error region of the [synthetic curve](../acousticsensitivity/README.md).
The relay therefore doubles the number of acoustic transmissions to
288 and eliminates these losses by construction. The panel isolates
the surface decision under that favourable acoustic assumption.

| Budget per buoy | Two-hop routing policy | Timely out of 144 | Urgent out of 36 | Surface cost across both buoys |
|---|---|---:|---:|---:|
| 24 J | Fastest feasible | 27.25 | 3.62 | 48.00 J |
| 24 J | Least expensive feasible | 61.15 | 8.90 | 47.99 J |
| 24 J | Reserve one coastal attempt | 46.29 | 9.69 | 45.80 J |
| 216 J | Fastest feasible | 123.67 | 21.50 | 276.70 J |
| 216 J | Least expensive feasible | 117.60 | 21.50 | 114.10 J |
| 216 J | Reserve one coastal attempt | 117.60 | 21.50 | 114.10 J |

At 24 J per buoy the cheapest feasible route gained **33.90 timely
receipts** over the fastest one, with a paired 95% bootstrap interval
of 29.46 to 38.29. At 216 J it lost 6.06 receipts (4.40 to 8.00 fewer).
Both strategies then passed over the same number of readings, but
the cheaper route exposed more deliveries to cancelled vessel returns.
At the low budget even satellite-only service delivered 71.44 readings,
yet none was urgent. The [full comparison](routes.csv) reports these
trade-offs, including the direct paths. Its final four columns count
deployments and give the mean difference from fastest feasible service
and the pointwise interval from 2,000 whole-deployment resamples.

## What was held fixed?

The native and scaled experiments use different acoustic models.
The latter sends a single 1.1 s probe per hop with a propagation
speed of 1,500 m/s. It models link opportunities, without claiming
that a 33-byte observation fits in a JANUS baseline packet. Both
paths use the same first-hop random variate. At the buoy the next
integer second starts service. The study treats the three measured
handoff-to-receipt durations as constant even when handoff time changes.
There is no contention between epochs. A new VDE allocation at a
different phase of its frame can take a different time in a native run.

The two buoys share coastal, satellite and collection opportunities
drawn in blocks of six, four and eight epochs with probabilities 0.60,
0.75 and 0.65. One fifth of collection blocks advertise a 17 s later
return. Independently, one tenth lose the return contact after pickup.
Policies see planned times and current availability, never future
cancellations. Fixed bearers attempt service whenever available and
affordable. The three switching policies first exclude late routes.
The hybrid uses fastest service for alarms and retains 3 J while
routing routine readings by cost.

The handoff costs of 3 J, 0.5 J and 0.1 J for terrestrial VDE, satellite
VDE and BPv7 reproduce the [adaptive](../../../showcases/maritimegatewayvde/adaptive/omnetpp.ini)
and [unified](../../../showcases/maritimegatewayvde/unified/omnetpp.ini)
gateway estimates. These are selection inputs. The totals exclude
sensing, underwater transmissions and vessel energy. Budgets, geometry,
contact probabilities and alarm schedules are sensitivity choices.
The native runs used OMNeT++ 6.5.0 and INET 4.8.0. All nine reduced
results matched across debug and release. See [run provenance](record.json).
