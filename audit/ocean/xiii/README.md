# Observatory XIII · When a backup path delays a warning

**Waiting for coastal service produced a warning 18.23 s earlier** than
using every ready path when the coast reopened at 74 s. If the coast
stayed unavailable, waiting lost all six reports. The choice depends on
how long the outage lasts and which readings the shore station already
has.

The [experiment](../../../showcases/observatoryxiii/README.md) follows
two scans by three underwater sensors through a moving autonomous
underwater vehicle (AUV) to a surface buoy. Sensor 42 detects the
synthetic event at 63 s. The detector at shore can warn as soon as it
has high readings from all three neighbouring sites. The time axis below
starts at that first sample.

![Both policies deliver six reports. When only coastal service reopens, sensor 44 completes the warning after 17.77 seconds. Using every ready path sends both of its reports by vessel and delays the warning to 36 seconds.](recovery.png)

## Follow the third sensor

The [packet histories](packets.csv) show why restoring a link does not
immediately recover the warning. In panel A, the buoy queues the first
scan until the coast reopens 11 s after the event. Sensor 44 completes
the set at 80.773 s of simulation time. In panel B the gateway has
already handed off the first scan, sending sensor 42 by satellite and
the other two by collection vessel.

The second scan gives the buoy another chance. The coastal service
delivers the newer readings from sensors 42 and 43 before the first
ones arrive. Yet at 81.566 s, when sensor 44's second reading reaches
the buoy, the satellite request is still open and the terrestrial request
for sensor 43 will remain open until 85.466 s. The gateway therefore
sends the last reading by vessel too. The first reading from sensor 44
reaches shore at 99.000 s, finally triggering the warning.

| Paths available in addition to the returning coast | Delivered | Warning delay (s) | Arrivals overtaken by a newer reading | Time with fresh information |
|---|---:|---:|---:|---:|
| None | 6/6 | 17.773 | 0 | 11.50% |
| Satellite | 6/6 | 17.773 | 1 | 15.54% |
| Collection vessel | 6/6 | 19.586 | 3 | 18.40% |
| Both | 6/6 | 36.000 | 2 | 9.39% |

All four cases eventually deliver the same observations. The vessel-only
backup gives the most time with a fresh reading, although its warning
comes later than the two fastest cases. The result supports testing
gateway decisions against a warning objective in addition to packet
delivery. The gateway in these runs has no feedback from the detector.

## What survives a persistent outage?

The first eight rows of the [native summary](summary.csv) cover every
combination of terrestrial VDE, satellite VDE and bundle service through
the collector. Each service is either available to the gateway during
[64, 90) s or unavailable throughout the workload. VDE is the data
exchange service of the VHF Data Exchange System. The four combinations
with the coast available all used terrestrial service for every report.

| Persistent condition | Delivered | Warning delay (s) | Mean age at receipt (s) | Time with any information |
|---|---:|---:|---:|---:|
| Coast available | 6/6 | 7.586 | 1.484 | 93.15% |
| Satellite and collector | 6/6 | 36.000 | 27.403 | 41.99% |
| Collector alone | 6/6 | 37.000 | 28.500 | 40.00% |
| Satellite alone | 1/6 | — | 33.421 | 14.77% |
| No service | 0/6 | — | — | 0% |

A satellite handoff at 64 s succeeds at shore at 96.421 s and completes
at the gateway at 101.192 s. The gateway allows one outstanding satellite
request, so by completion the window has closed. Without a collector,
the other five reports expire in the gateway queue. With a collector,
they cross the delay-tolerant network (DTN) as BPv7 bundles.

Delaying the collector's shore contact from 98 to 114 s in `ShipDelay`
changes the outcome again. The vessel still accepts five bundles but
forwards only three, all from the second scan. The two missing readings
were generated at 66 and 69 s, so their 40 s lifetimes end before contact.
Four observations arrive in total and the warning takes 53.000 s. The
40 s limit applies to each transfer. It does not impose a 40 s deadline
on the entire warning.

## How delivery and warning probabilities differ

The [sensitivity table](resilience.csv) weights the eight persistent
conditions, keeping the six generated observations fixed. Suppose each
service has a 10% chance of being unavailable for the whole workload,
independently of the others. The probability of a particular combination
with two available services is then 0.9 × 0.9 × 0.1. For each enabled
set, the calculation uses the native run with just the surviving services
enabled. Packet delivery selects one of the six observations uniformly.
Warning success counts the event once, and the 20 s objective allows
both scans plus 2 s after the final sample.

| Enabled services | Delivery probability | Warning probability | Warning within 20 s |
|---|---:|---:|---:|
| Coast | 90.00% | 90.00% | 90.00% |
| Coast and satellite | 91.50% | 90.00% | 90.00% |
| Coast and collector | 99.00% | 99.00% | 90.00% |
| All three | 99.15% | 99.00% | 90.00% |

For example, the satellite alone can rescue one observation but cannot
complete a three-site warning. With all three paths enabled, satellite-only
survival contributes 0.1 × 0.1 × 0.9 ÷ 6 = 0.15 percentage points to
delivery. The collector can complete the warning, but only after 20 s.
If a shared outage disables all services together with probability 0.1,
all three columns fall to 90% for every enabled set. The table also
includes outage probabilities of 0, 0.5 and 1. These are exact averages
under illustrative assumptions. No field failure rates, independent
packet trials or fitted outage probabilities enter the calculation.

## Recovery below the surface and at the gateway

The AUV crashes at 62 s and restarts at 73 s in the two relay controls.
In `RelayRestart` its acoustic modem returns to its configured off state.
The power trace drops to zero at 62 s and stays there. Changing only
`initialRadioMode` to `receiver` in `RelayRecovery` restores the second
scan. INET's `Radio::handleStartOperation` reapplies that setting on
startup, while `AckingMac::handleStartOperation` checks for queued
transmissions. Powering up the node alone leaves this receiver inactive.

| Case | AUV transmissions | Gateway admissions | Delivered | Warning delay (s) | AUV modem (J) |
|---|---:|---:|---:|---:|---:|
| Healthy | 6 | 6 | 6 | 7.586 | 13.361 |
| RelayRestart | 0 | 0 | 0 | — | 6.200 |
| RelayRecovery | 3 | 3 | 3 | 19.586 | 11.730 |
| GatewayRestart | 6 | 3 | 3 | 19.586 | 13.413 |

The gateway application shuts down cleanly in `GatewayRestart` and
returns at 73 s. This loses the first scan one hop later than the
successful AUV recovery. Both cases warn 9.586 s after startup. The
slightly higher AUV modem energy than in Healthy reflects the three
additional frames it hears. The buoy records three UDP drops at the
closed port and three acoustic transmissions. INET's UDP handler requests
an ICMP port-unreachable reply on each drop.

A separate release diagnostic replacing shutdown with a crash stopped
at 73 s because the [satellite service](../../../src/ardora/applications/maritimevde/MarineSatMultiBearerGateway.cc)
requires confirmation that the old binding closed. This rejected run
is excluded from the 16 complete simulations. To reproduce it from
`showcases/observatoryxiii` with the ARDORA environment active, run

~~~bash
ardora --release -c GatewayRestart -r 0 -u Cmdenv \
    "--*.scenarioManager.script=xml(\"<scenario><crash t='62s' module='gateway.app[0]'/><startup t='73s' module='gateway.app[0]'/></scenario>\")" \
    --result-dir="$(mktemp -d)"
~~~

## Measurement boundaries

The [analysis](../../../showcases/observatoryxiii/study.py) counts each
source and sequence once at shore. An absent age or delay remains blank.
Age at receipt subtracts the generation timestamp from arrival time.
The [information age integral](../../../examples/maritimegateway/scripts/observation_freshness.py)
instead follows the newest delivered timestamp at each site over [63, 123) s.
It advances continuously between arrivals and ignores overtaken readings.
The mean uses only time after a site's first receipt. Defined and fresh
fractions both divide by the full 180 site-seconds. Fresh means at most
one 12 s sampling interval old, including time after the last scan.

Power integrates over all 123 s. The healthy case consumes 64.258 J
across five acoustic modems and 114.498 J across the surface station's
two VDE transmitters. The [synthetic transmitter profile](../../../showcases/maritimegatewayvde/adaptive/energy.ini)
draws 0.5 W terrestrial and 0.4 W satellite when idle, so 110.7 J is
idle demand alone. The native integration is checked against recorded
mean power and, for VDE, transmitter state intervals. Energy excludes
VDE receivers, bundle transfers over Ethernet, sensing and propulsion.
The AUV follows a prescribed track. The collector's contacts represent
its voyage without simulating its motion.

The [release record](record.json) identifies the inputs, libraries and
outputs of the run at base revision `45f3bb83` with OMNeT++ 6.5.0 and
INET 4.8.0. A separate debug campaign matched all 16 event counts and
produced byte-identical packet, summary and resilience tables. All cases
share one synthetic event and seed zero. These controls establish the
consequences of the specified failures and service schedule. They cannot
establish reliability at sea.
