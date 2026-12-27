# Autonomous Underwater Observatory III

Use [the walkthrough](doc/index.rst) to follow one observation. Use
[the study](../../audit/ocean/iii/README.md) to decide which results transfer
to a larger deployment. All commands below run from a configured ARDORA
checkout with the corresponding INET and ARDORA libraries, GNU time,
a C++17 compiler and Python with NumPy. Each output directory must be new.

```bash
source ./setenv
work=$(mktemp -d)
for mode in release debug; do
    python3 tests/maritime/maritime.py coastal --mode "$mode" --jobs 2 --output "$work/$mode" || exit 1
done
cmp "$work"/{release,debug}/observatoryiii/controls.csv
cmp "$work"/{release,debug}/observatoryiii/path/results.json
export OPENBLAS_NUM_THREADS=1
python3 showcases/observatoryiii/check.py --mode release --study --jobs 4 --output "$work/study"
python3 showcases/observatoryiii/replay.py --mode release --output "$work/study"
python3 showcases/observatoryiii/verify.py "$work/study"
```

The smaller `observatoryiii` runner selection runs the 13 INET paths and 20
mission controls in CI. The `coastal` selection adds [native access and
routing](../nativeocean/README.md), [spatial propagation and measured
replay](../coastalchannel/README.md), [navigation](../oceannavigation/README.md)
and [gateway transactions](../maritimegatewayvde/unified/IDENTITY.md).
For the recording, run `ardora --release -u Qtenv -f path.ini -c Retry -r 0`
in this directory. Choose Fusion and reset the application palette to
Fusion colors before recording.

## From instrument to shore

[Observation.h](../../src/ardora/applications/observatoryfleet/Observation.h)
defines the immutable record. The four initial bytes are version 2,
temperature 1, millidegrees Celsius 1 and validity 0 or 1. Big-endian
unsigned 32-bit fields carry source, boot epoch and sequence, followed by
unsigned 64-bit acquisition nanoseconds, signed 32-bit temperature, then
32-bit clock domain and mapping version. Total length is 36 bytes.
A source increments the epoch before sequence reuse. An identical record
is a duplicate. Different bytes for the same key are a conflict. Map time
is acquisition time plus the recorded mapping's offset. Unknown, expired,
future or invalid conversions and uncertainty above 1 ms exclude a
reading from live estimates. The fleet uses a common reference clock.

* The INET UDP fixture prefixes a one-byte acknowledgment flag and a
  four-byte attempt number. Model-specific link, network and transport
  headers increase the frame to 104 bytes. The detector checks the original
  bytes and outstanding attempt. A half-open contact excludes a completion
  exactly at closing time, including a returning acknowledgment.
* A batch begins with version 2 and a one-byte count from 1 to 255. The
  mission limits a batch to 16. The acquisition hop adds three 32-bit
  words for site, task and retry. The backhaul uses bundle, attempt and
  gateway. Offloading preserves the batch unchanged.
* A terrestrial VDE retry splits the envelope into slices of at most 204
  bytes, preceded by bundle, attempt, zero-based fragment index and count
  (4, 4, 1, 1 bytes). Link ID 17 uses native type 92 encoding and CRC.
  Each packet contains one link identifier and 234 information bytes.
  Decode and reassemble before acknowledging. Repeated fragment bytes
  must agree. Discard incomplete assemblies with the attempt.
* The separate [native path](../nativeocean/README.md) uses actual INET
  radio, MAC and forwarding modules. The 512-site deployment transports
  bytes in OMNeT++ packets with explicit endpoint modules, a service
  schedule and a packet-level error decision. Native contention and
  navigation sensor exchanges are tested separately. The reduced model
  substitutes a scheduled batch receipt only on the site-to-AUV hop.
  [Observatory II](../observatoryfleet/README.md) retains its own original
  four-sector batch assumptions and checker.

## Frozen deployment

[design.json](design.json) defines the runs and limits. Seed ranges exclude
their upper endpoint. The [E4CO chart](../coastalchannel/README.md) uses
east, south and depth in metres. Start at midnight UTC on 1 June 1990.
Station 830A contributes one real daily level, stamped at noon, over a
separate monitoring link. Station 208A at Vigo is withheld. Neither series
drives the constructed warm events. The map is a noncommercial derivative
of MBAR24 2024 CC-BY-NC 4.0 ihm.es, © Instituto Hidrográfico de la Marina.
Unsuitable for navigation.

For site index i, vehicle count V and route R, sector k = i modulo V,
row q = floor(i/V). The sector centre is
(−140 + 360k/(V−1), −520 − 55R − 45(k modulo 4), 7).
Add (5(q modulo 8) − 17.5, 5 floor(q/8) − 17.5, 3) for the instrument.
The source is i+1. Vehicles use linear tracks to the centre and back to
a gateway at x = −140 or 220, y = 20, depth 5. The gateway lane depends
on vehicle and task. Berths have the same x coordinates and y = 0.
Every straight leg is checked against bathymetry. Separation is the
minimum between point tracks on each interval of constant velocity.
Returns use nominal 1.5 m/s and a range-based distance estimate.
Navigation uses fresh synthetic three-anchor fixes with bounded range and
pressure error. Only the separate navigation study carries inertial state
through acoustic outages.

At 60 s and every three hours thereafter the authority opens a bid round.
The 16 s deadline allows 64 reserved slots. Bid messages encode vehicle,
task, age, trip time, projected reserve, available time, position uncertainty
and berth wait in thousandths. Reject offers below 24 kJ return reserve,
with under 90 s contact opportunity or over 2 m uncertainty. The auction
minimizes trip seconds + 0.05 × wait seconds + 100 × uncertainty metres
− 0.001 × reserve joules − 0.01 × report age seconds, then vehicle ID.
These weights are design choices. Fixed allocation accepts only the
sector's designated vehicle. Central recovery uses cyclic priority.
The authority serializes claims in sector order and issues a 4,000 s
lease. Recovery policies offer unfinished work again after 4,800 s.
Only the authority can commit completion. The native eight-vehicle fixture
exercises group delivery, lost awards, competing claims and stale epochs.

In the fault scenario the vehicle indexed by seed modulo V stops bidding in
rounds 2–4 of each 40-round cycle. The first award for sector zero is
lost in round 1 of every eight. Dock 0 fails in round 3 of every 40.
Both terrestrial paths fail in round 1 of every five. All three are down
from 43,200 through 49,200 s each day, end excluded. The blackout control
blocks the entire backhaul. The handover control drops cellular coverage
halfway through its first transmission and restores it 300 s later.

### Service and power

* Poll slots are 1.6 s apart with one retry after 0.8 s. The acoustic
  receiver uses 8 kbit/s, the [synthetic BPSK curve](../coastalchannel/README.md),
  the sum of direct and reflected gains, 2 nW reference signal and a
  further 3% erasure probability. Random draws use deployment, process,
  site and task. Extra retries cannot change the temperature sequence.
* Clear aligned offload within 25 m uses 1 Mbit/s optical service.
  Otherwise use 64 kbit/s induction within 2 m, then acoustic. Alignment
  and obstruction are scheduled controls. Loss of contact discards the
  partial transfer. The retry uses the same identities.
* The replaceable cellular service charges 40 ms plus serialization at
  256 kbit/s. A loss anywhere in the interval fails the transfer. VDE
  service uses 250 ms setup, slots of 60/2250 s and native burst timing.
  Satellite service uses 300 ms uplink and 280 ms downlink overhead at
  64 kbit/s, followed by a 10 ms, 10 Mbit/s ground link. Gateways
  serialize their queues. After two seconds without a receipt try the
  next bearer. After satellite, wait 600 s. Shore returns a separate
  100 ms control packet. No external cellular radio is required.
* Instruments start with 92–114 J, consume 36 µW at rest, 4.8 mJ per
  measurement, 0.5 W transmitting and 0.2 W receiving the sample receipt.
  Radio impulses are booked at service start or receipt. AUVs start
  at 240 kJ, draw 0.6 W hotel load and another 40 W moving. Acoustic
  receive and transmit costs are 0.2 and 0.5 W. Offload uses 0.5 W.
  The dock supplies 195.8 W, halved above 80% charge, at 86.5% conversion
  efficiency. Excess input is rejected. Charge lasts at most 610 s in
  ordinary operation. A 750 s lease never overrides the berth sensor.
  Failed requests wait 90 s, up to 40 tries. The stall control keeps
  the vehicle physically present for 400 s beyond expiry.
* Reconcile initial plus accepted energy against remaining storage and load,
  and supply against accepted, rejected and conversion losses. Tolerance
  is 10 µJ per AUV and 100 µJ across the exported fleet. Energy per unique
  delivery includes sensors, vehicles, rejected supply and conversion loss.
  The separate gateway and shore estimates use 1 W per gateway plus 4 W
  during backhaul service, and 2 W at shore plus 0.1 J per receipt.
  These are scenario budgets. They exclude detailed radio state transitions
  and satellite infrastructure.

### Scoring

At t = 0 and every 1,200 s, monitoring sites measure a constructed 12 °C
background or a 16 °C one-hour front with independent ±0.25 °C reading
error. The daily onset is uniform over seconds 7,200–71,999 and advances
90 s per sector. Periodic sampling measures every three hours. Threshold
sampling enters the hot state above 14.5 °C and leaves below 13.5 °C.
Energy-aware sampling increases the minimum hot report gap from 20 to
60 minutes below 35% initial energy. The maximum scheduled gap is three
hours while powered.

Acquisition and scoring use [0, horizon). Accrue continuous energy through
the horizon. Delivery takes precedence over other copies. Undelivered
records expire after six hours. Until then a source, AUV or gateway retains
custody, including during retries. Map scoring starts at 600 s, then every
1,200 s after same-time arrivals. Use the latest valid acquisition, initially
12 °C. Retain stale values for full-grid root mean square error. A cell
counts as fresh through age four hours. Observed-cell error excludes only
cells without an estimate. Time to first depletion is censored at the
horizon if the first-empty field is absent.

Shore issues a warning at or above 14.5 °C for a fresh update after a
two-hour refractory period. Match the first unused warning in the four
hours from each onset, across the entire deployment. Score remaining
warnings per day and latency only for matches. Missing denominators leave
empty fields. In raw counter columns a blank means the event never occurred.
The [inference code](intervals.py) preserves complete blocks and declares
the decision open for undefined, constant, sparse or inadequately covered
contrasts.
