# Observatory XIII · When a backup path delays a warning

If the coastal station comes back before the next scan, should the buoy
have waited? In this experiment a gateway that waits warns 18.23 s
earlier than one that uses every available service. Both deliver all six
reports. The [arrival timeline and measurements](../../audit/ocean/xiii/README.md)
show which sensor makes the difference.

## Repeat the experiment

Use a Git checkout with the [matched ARDORA and INET libraries](../../README.md#build-ardora)
built for the selected mode. From the repository root, use Python 3.11
or later and a fresh output directory.

~~~bash
source ./setenv
work=$(mktemp -d)
study=showcases/observatoryxiii
archive=audit/ocean/xiii
python3 -m unittest discover -s "$study"
python3 "$study/run.py" "$work/release" --mode release
for table in packets summary resilience; do
    cmp "$work/release/$table.csv" "$archive/$table.csv"
done
~~~

Repeat with `"$work/debug" --mode debug` for the other build. To check a
saved campaign and regenerate the tables, use
`python3 "$study/run.py" "$work/release" --replay`. Keep the native run
directories together with `environment.json` and `runs.json`. The
[runner](run.py) records library paths, build identities, input hashes,
effective configurations and the hashes of both captures, log, scalar
and vector files. It writes the three tables and a portable `record.json`
after checking the 16 runs. Replay checks the saved evidence independently
of the currently loaded libraries. To draw the timeline with Matplotlib,
run `python3 "$archive/plot.py" "$work/release" "$work/recovery.png"`.

## What the network does

The [network](RecoveryNetwork.ned) adds INET's scenario manager to
[Observatory XII](../observatoryxii/README.md). Three acoustic sensors
send through an autonomous underwater vehicle (AUV) to a surface buoy.
The AUV follows the same prescribed eastbound track, starting at
(87, 50) m and travelling at 1 m/s. The buoy has access to terrestrial
and satellite VHF data exchange (VDE) through the surface radio station.
A separate vessel can carry bundles to shore using the Bundle Protocol
version 7 (BPv7), a form of delay-tolerant networking (DTN).

At 63, 66 and 69 s, sources 42, 43 and 44 report high readings. Each
sends a new reading 12 s later, carrying a new sequence number and
creation time. Within this short exercise all six readings belong to
one 20-minute frame in [XI's detector](../observatoryxi/model.py).
Only received readings enter the detector, which runs after simulation.
A second report from the same site can improve freshness or replace
a lost first reading. A warning still needs three distinct sites.

Every report expires 40 s after generation. The [configuration](omnetpp.ini)
uses this sensitivity setting so even the final reading expires before
the 123 s horizon. At each gateway opportunity the shortest estimated
delay among ready services wins. The [inherited VDE](../maritimegatewayvde/adaptive/omnetpp.ini)
estimates are 5 s terrestrial and 12 s satellite. The [bundle estimate](../maritimegatewayvde/unified/omnetpp.ini)
is 18 s. These estimates rank the choices. Actual service times come
from the simulator. The collector can receive bundles during [72, 88) s
and reach shore during [98, 106) s over scheduled Ethernet contacts.

## Separate permanent and temporary failures

The first eight configurations in the [runner](run.py) cover all subsets
of the three services. An available service accepts handoffs between 64
and 90 s, subject to readiness. An unavailable service has a window that
ends before sampling starts. These interventions represent known service
outages at the gateway. They leave the underlying radio stations running.

The remaining cases change the timing or location of the failure.

* In the four `CoastRestore` variants, coastal service reopens at 74 s.
  Vary satellite and vessel availability independently. Follow the
  second report from sensor 44 through each configuration.
* In `ShipDelay`, compare the collector's accepted bundles with the
  bundles it forwards when the shore contact shifts to [114, 122) s.
* In `RelayRestart` and `RelayRecovery`, the AUV crashes at 62 s and
  starts again at 73 s. Only the acoustic radio's initial mode changes.
* In `GatewayRestart`, the observation gateway application shuts down
  at 62 s and restarts at 73 s. The buoy's modem stays powered.

## Read the evidence

In `packets.csv`, each source and scan identifies one observation per
case. Times are absolute picoseconds. The [analysis](study.py) checks
the embedded identity, timestamp, payload and unchanged bytes across
both sink traces. It reconstructs the gateway's ready services using
open windows and outstanding radio requests, then checks each handoff
and completion. The native counters independently account for relay
transmissions, admissions, queue expiry, bundle transfers and delivery.
A collector copy can expire even after successful forwarding.

`summary.csv` gives one row per simulation. The [results](../../audit/ocean/xiii/README.md)
define the lifetimes, age windows and power boundaries. The probability
calculation in `resilience.csv` uses only the first eight configurations,
with explicit weights for permanent outages. All native runs use run 0
and seed 0, with no warmup. These controlled comparisons hold the offered
traffic fixed and do not estimate how often a failure occurs at sea.
