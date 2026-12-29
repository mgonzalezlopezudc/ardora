# Observatory XIV · How long can the buoy afford to wait?

**A short wait can recover much of the benefit of a returning coastal
station while retaining a way to warn during a permanent outage.** With
coastal service back at 74 s, the adaptive buoy warned after **22.706 s**,
compared with **36.000 s** for the existing policy. With no recovery both
warned after 36.000 s and delivered all six readings. A buoy relying
entirely on the coast was fastest when it reopened and silent when it
stayed down.

These results describe a controlled six-reading survey. The adaptive
rule also has costs. On healthy links it saved a coastal attempt by
sending the last reading via a vessel, which reduced the time with fresh
information at shore. Across the paired outage schedules below, it tied
the existing policy on warning probability and conditional delay.

## Which reading supplies the third site?

Sensors 42, 43 and 44 report high readings at 63, 66 and 69 s, then repeat
12 s later. An autonomous underwater vehicle relays the readings to a
buoy. Each report expires 40 s after generation. The [warning detector](../../../showcases/observatoryxi/model.py)
needs high observations from three distinct sites in the same frame.
Either scan can supply a site's vote. We measure delay from 63 s and
leave it undefined when a site is missing.

![Two reports per policy from sensor 44. During recovery the second report arrives first under bounded and adaptive waiting. With permanent loss, both policies rely on the first report, while both coast-only reports expire.](waiting.png)

| Policy | Warning with recovery | Fresh time with recovery | Warning without recovery | Receipts without recovery |
| --- | ---: | ---: | ---: | ---: |
| Existing | 36.000 s | 9.39% | 36.000 s | 6/6 |
| Coast only | 17.773 s | 11.50% | None | 0/6 |
| Bounded | 21.853 s | 10.96% | 36.000 s | 4/6 |
| Adaptive | 22.706 s | 13.44% | 36.000 s | 6/6 |

All four policies deliver six reports when the coast returns. The
existing policy sends both readings from sensor 44 through a collection
vessel using delay-tolerant networking (DTN). Its first reading reaches
shore at 99.000 s. A buoy restricted to terrestrial VHF data exchange
(VDE) keeps the first reading in its queue until the terrestrial request
for sensor 43 completes at 80.666 s. Shore receives sensor 44 at 80.773 s.

The bounded buoy allows 11 s of voluntary waiting after admission. Sensor
44 exhausts that limit at 80.566 s, about **99 ms before** the coastal
path becomes free. Its first report leaves by satellite. The second
goes by terrestrial VDE and reaches shore at 84.853 s, well before the
satellite report at 96.421 s.

The adaptive buoy has seen no coastal service when sensor 44 first
arrives, so it waits only 3 s before submitting a bundle. When the
second reading arrives at 81.566 s, the terrestrial path is busy, but
the buoy last observed it ready at 78.563 s. This recent observation
allows a longer wait. The buoy dispatches at 85.566 s and shore receives
the report at 85.706 s. The [choice log](choices.csv) and [packet
histories](packets.csv) show these events at picosecond resolution.

## What changes when the collector is late?

With no coast, a single satellite request occupies that path while the
buoy submits other reports as bundles. The collection vessel accepts
bundles during [72, 88) s. Under bounded waiting, sensor 43's second
bundle reaches the local agent at 89.563 s. The agent accepts it, but
the vessel has already left. Sensor 44's second reading expires in the
buoy's queue. The earlier reports still supply all three sites.

In `ShipDelay`, the vessel's shore contact moves from [98, 106) s to
[114, 122) s. The gateway makes **identical choices** in both runs for
each policy. The existing and adaptive policies now deliver four reports
and warn after 53.000 s. Bounded waiting delivers just the two readings
from sensor 42, so the warning disappears. A successful local bundle
admission alone cannot establish that a site was heard at shore.

## Does sharing an outage change the result?

Each of three services accepts new handoffs in either the early window
[64, 76) s or the late window [98, 110) s. This gives each service
12 s of availability and 48 s of downtime during the 60 s scoring
interval. Requests already in flight can complete later. The letters
in `ELE`, for example, mean early coast, late satellite and early DTN.
Coast-only disables the two alternatives in both designs.

The independent design assigns equal weight to all eight combinations.
To obtain the common-cause comparison, retain each combination's coastal
window and give both alternatives that same window. Thus `ELE` pairs with
`EEE`, while `LEE` pairs with `LLL`. Each service still has four early
and four late windows. The [eight pairs per policy](pairs.csv) reuse
the measured all-early and all-late cases. These are exact probabilities
under the stated weights. A single seed supplies the traffic and radio
realization in each cell.

| Policy and outage design | Warning probability | Mean delay given warning | Delivered | Time with data at shore | VDE transmitter energy |
| --- | ---: | ---: | ---: | ---: | ---: |
| Existing, independent | 87.5% | 20.693 s | 77.08% | 62.72% | 113.592 J |
| Coast only, independent | 50% | 7.586 s | 41.67% | 50.45% | 112.282 J |
| Bounded, independent | 87.5% | 22.123 s | 72.92% | 62.01% | 114.117 J |
| Adaptive, independent | 87.5% | 20.693 s | 77.08% | 62.65% | 113.879 J |
| Each policy, common cause | 50% | 7.586 s | 41.67% | 50.45% | 112.282 J |

All policies warn within 20 s in exactly half the schedules. With a
common cause only the all-early case yields a warning, so the apparently
short mean omits every late case. Independent alternatives rescue three
late-coast cases. Those additional warnings take longer, raising the
conditional mean. None of the late cases adds fresh time under the 12 s
criterion. Every row has 11.59% fresh time and zero duplicate receipts.
The [weighted results](resilience.csv) include separate energy components.

### Local expiry and shore delivery can disagree

Eight satellite requests return [VDE_EXPIRED, result 3](../../../src/ardora/linklayer/vdes/ter/VdeServiceRequest.msg)
to the buoy. **Seven already have a valid shore receipt.** In `ELE`,
the existing policy sends sensor 43's second report at 98 s. Shore
records it at 115.621 s, before the local request expires at 118 s.
The successful receipt counts for delivery even though the transmitter
records a failed request.

By contrast, in `LLE` with bounded waiting the satellite request for
sensor 42's second report expires at 115 s. The satellite records one
ground handoff and the shore sink records one expired arrival. The sink
counter gives no timestamp for that rejection, so the receipt field
remains empty. The [summary](summary.csv) separates
`sat_expired_with_receipt` from `expired_at_shore`, and the packet table
keeps the local `completion_result` separate from `outcome`.

## Where do the energy and age limits bind?

In `Limited`, the allowance for dispatch is 3.5 J. The existing and
bounded rules spend 3 J on terrestrial service and 0.5 J on satellite,
then have nothing left for the third site. Coast-only can afford one
reading. Below 6 J, the adaptive rule instead ranks qualifying paths by
estimated energy. Six bundle admissions consume 0.6 J and yield a warning
after 37.000 s. With a zero allowance (`Exhausted`), every report expires
in the queue even though all paths open.

In `Healthy`, the full 18 J allowance covers six coastal attempts. All
policies warn after 7.586 s, but the adaptive policy switches to a bundle
for the last report when 3 J remains. Fresh time drops from 35.05% to
29.36%. The 6 J threshold, 3 s and 11 s waiting limits and 12 s memory
are sensitivity choices. They span two coastal attempts, an intersensor
gap, the recovery interval and one scan respectively. The recovery
example motivated the design and is unsuitable for estimating performance
on unseen deployments.

In `Stale`, the sole coastal window opens at 98 s. The estimated 5 s
delay places the first arrival exactly at its 103 s deadline, so all
policies reject the attempt. The first three reports expire in order.
Only sensor 42's second report reaches shore. The 11 s bound applies
to voluntary waiting while a feasible alternative exists. It cannot
force service when all paths are closed or too late.

### Measurement boundaries

The allowance is a ledger of estimated attempt costs. **Do not add it
to the measured radio energy.** Across 123 s the three sensor modems
consume 38.385 J, the vehicle modem 13.361 J and the buoy modem 12.512 J.
These loads stay constant across all 60 runs. Terrestrial and satellite
transmitters draw 0.5 W and 0.4 W when idle, together accounting for
110.7 J before transmission. Active loads are 25 W and 12 W. We integrate
native power vectors and verify the transmitter totals separately from
their state intervals. Sensing, vehicle propulsion, VDE receivers and
the vessel's Ethernet bundle transfers fall outside these meters.

Delivery counts distinct source and sequence pairs among six offers.
An identical additional receipt at the intended sink counts as a
duplicate. Conflicting bytes or an unexpected route fail verification.
Age at receipt subtracts generation time from arrival time. Information
age instead tracks the newest received timestamp per site and ignores
overtaken reports. Its mean covers time after the first receipt at each
site. Coverage and fresh time both divide by all 180 site-seconds in
[63, 123) s. Fresh information is at most 12 s old.

## Evidence and reproduction

Follow the [run instructions](../../../showcases/observatoryxiv/README.md)
to repeat the study. The [release record](record.json) and [debug
record](record-debug.json) identify the base revision before the XIV
additions, hash the changed sources and analysis, and record the builds,
machine, seed and output digests. Both modes ran all 60 configurations
for 294,133 events per mode. All five result tables and the [raw
archive](raw.tar.gz) matched byte for byte. The archive retains both
native recorder CSVs and the gateway choices for every run, together
with selected scalar lines from the gateway, collector, sinks, satellite
and power meters.

The original 16-run [XIII suite](../xiii/README.md) passed before the
extension. Repeating it afterward in release and debug preserved every
event count and both recorder streams. In XIV the runner checks all
overlapping packet and summary fields against XIII. The two native
recorder streams also matched byte for byte in all eight overlapping
controls. XIV adds decision timers. For example, the existing policy in
`CoastRestore` logs a review at the first admission, while all services
are closed. This increases the event count from 5,032 to 5,033.

Independently reconstructing readiness from service windows and request
completions checks all 744 choices. Replacing the 74 s reopening with
permanent loss preserved all earlier choices, including the recorded
inputs and review times. There were four such choices for the existing
policy, one for coast-only, eleven for bounded waiting and twelve for
adaptive waiting.
