# ARDORA underwater sensing and communications programme, U17–U30

See the [U17–U30 audit](../../audit/ocean/README.md) and [U31–U40 experiments](maritime-u31-u40.md) for the latest underwater comparisons and their limits.

**Implementation record and plan · 27 December 2026 · baseline cdc19ddc on main**

Start with a temperature front crossing three submerged sensors. Can the buoy
tell when the front passed each station? A perfect packet count can hide a slow
sensor, a sampling interval longer than the event or a clock that puts the
stations in the wrong order. Use separate controls for sensor lag (U17), clock error (U18) and
events missed between samples (U24). U30 brings those measurements
together in a three-station network.

Extend the [U7–U16 programme](maritime-u7-u16.md) in standalone ARDORA.
Use the [inventory](maritime-inventory.md) and [observatory record](maritime-observatory.md)
to find controls. The sections below retain the original design targets.
Use the [qualification register](../../doc/project/evidence/qualification.md)
for the scope of the checks that ran.

## Implementation and evidence

| Packages | Runnable implementation | Scope |
|---|---|---|
| U17, U24, U26, U29, U30 | [Living Ocean](../../showcases/livingocean/README.md) and [oxygen quality](../../showcases/livingocean/quality.md) | Fixed-point sensing, alerts, live estimates, local management, offline CF conversion and quality checks. The nearest-station grid is scored offline. |
| U18, U20, U21, U23 | [Ocean access](../../showcases/oceanaccess/README.md) | Clock fit, contention, arrival guards, depth escape and passive detection. Six additional trials move one peer. The solver searches a finite grid offline. |
| U19 | [Reception-end decisions and two-band sensitivity](../../doc/project/evidence/model/acoustic/reception-end.md) | Synthetic complex-gain inputs and whole-frame decisions. Doppler tracking is evaluated offline. Empirical packet error remains open. |
| U22, U25, U28 | [Ocean transfer](../../showcases/oceantransfer/README.md) | Selective repair, parity, wake-up, harvesting and handover. The optional Block2 checks need MIoT f5efebb. |
| U27 | [JANUS request evidence](../../doc/project/evidence/model/janus/coverage.md) | BATHY and VELO selection. No environmental response codec. |

The controls used local changes over ARDORA cdc19ddc with INET d32fbda9
and OMNeT++ 6.5.0. Both modes used matching libraries. Each guide gives
the commands and expected results. The bounded controls establish
deterministic behavior for those settings. Claims about field performance,
full ISO management, mobile synchronization and comparative population
means require additional evidence.

## Delivery order

Each row groups packages into a wave. Within each package, implement A
before B. Solid arrows mark required inputs or within-package ordering. Dotted
arrows illustrate optional comparisons. Existing ARDORA and upstream INET are implicit.
The waves set priorities. Package labels without a letter include both
increments. The diagram shows cross-package dependencies and splits out
increments where timing matters. U29 B requires the oxygen payload.
Other sensor types can follow independently.

| Wave | Deliverables | Exit demonstration |
|---|---|---|
| 1 · First experiments | U17 sensor, U18 clock, U20 access, U21 routing, U23 listening | Trace one sample to the buoy, then isolate clock, contention, routing and detection failures in separate controls. |
| 2 · Link and data quality | U19 receiver, U22 transport, U24 estimation, U25 power, U29 data | Recover a missing segment and reconstruct a moving front. Report electrical joules per unique, accepted, unexpired sample. |
| 3 · Interoperation | U26 management, U27 JANUS, U28 handover | Change a remote setting, decode a report request and resume an interrupted transfer in independent scenarios. |
| 4 · Living Ocean Observatory | U30 combined experiments | Reproduce a missed event, identify its cause and compare remedies on identical environmental inputs. |

```mermaid
flowchart LR
    U17[U17 B Live sensors] --> U24[U24 Estimation]
    U17 --> U29[U29 A Data import]
    U17 --> U26[U26 Management]
    U18[U18 Clocks] --> B20[U20 B TDMA]
    U18 --> B23[U23 B Localization]
    U20[U20 A DACAP] --> B20
    U23[U23 A Listening] --> B23
    U22[U22 Transport] --> U28[U28 Handover]
    U24 --> U30[U30 A Observatory]
    U25[U25 Power] --> U30
    U30 --> B30[U30 B Field replay]
    U29 --> B30
    U29 --> B29[U29 B Quality checks]
    U17 --> O17[U17 Oxygen payload]
    O17 --> B29
    U19[U19 Receiver] -. comparison .-> U30
    U21[U21 Routing] -. comparison .-> U30
    U27[U27 JANUS] -. comparison .-> U30
```

U20 A uses asynchronous access and U23 A uses one receiver. Both can run
before synchronization exists. U19 can proceed on synthetic inputs while
empirical calibration remains open. U26 and U28 ship their own demonstrations.
Keep the observatory small enough to diagnose one failure at a time.

## Shared contracts

- **Ownership.** Keep maritime code under [src/ardora](../../src/ardora/).
  Reuse upstream clocks, energy storage, mobility and packet interfaces.
  Add opt-in NED types or parameters with legacy defaults. Keep scenario
  policies in INI files and conversion tools outside the runtime. Avoid a
  common base class until two consumers require the same behaviour.
- **Information available to a node.** Only a sensor queries the field for a
  measurement. The evaluator may query truth separately. Controllers use local
  readings and received messages. Log acquisition, local timestamp, transmission,
  reception and final acceptance separately. Simulation time is available to
  the evaluator, never a shortcut for clock correction or neighbour discovery.
- **Identity.** Preserve the [23-byte v1 header](../../src/ardora/applications/maritime/MarineObservationHeader.msg)
  and [18-byte Celsius payload](../../src/ardora/applications/maritime/MarineNumericReading.h).
  Within each source, distinguish acquisition sequence from generated
  record sequence. Preserve both across copies. Resolve batches to individual
  samples before scoring. An individual record uses acquisition time,
  a batch uses flush time with individual timestamps inside, and a bulk
  object uses one creation time across all segments. Delayed slot release
  must preserve these timestamps. Carry uncertain local time separately when studying clocks.
  Define a versioned payload and independent byte vectors before sending other
  quantities, quality flags or local clock metadata. Reject unsupported units.
- **Boundaries.** Name the coordinate frame, vertical sign, time origin and
  units at each adapter. Reject invalid configuration before starting. Count
  missing runtime data explicitly. Bound queues, retries, history and timers.
  Cancel timers on shutdown and define what persists on restart. Never treat a
  service acknowledgement as evidence of destination acceptance.
- **Cost.** Account for actual headers, probes, synchronization, feedback and
  retries. Integrate electrical power in watts over simulated seconds for
  joules. Report radiated energy separately. State which devices the total
  includes and compare at the same stop time.

## Wave 1 · Establish the five controls

### U17 · Oceanographic sensing

**First change.** Capture [NumericEverySample and NumericThreshold](../../examples/maritimegateway/numeric-workload.ini)
as unmodified controls. Derive separate configurations with `sim-time-limit = 45s`
(the inherited limit is 15 s), `recordCount = 41` and an absolute
`sampleTrace` path. Generate a CSV per station with header `timeNs,valueC`
and rows for seconds 0 through 40 inclusive, converting seconds to integer
nanoseconds. Run each file separately through both configurations. Use a
fresh directory for each recorder output.

Check 41 acquisitions and zero cap suppressions in each run. With a 1 °C
threshold, no silence reports, no extrema override and no batching, expect
sample indices 0 and the crossing second, with record sequences 0 and 1.
Every-sample reporting sends indices 0 through 40. Compare the complete
ordered bytes at source and shore, including the original sample times.
These runs isolate the field coordinate from the unchanged 150 m acoustic
path. Defer the shared-medium comparison to U30.

**A.** Add a point sampler and a temperature field under the underwater
application and environment models. Begin with a constant and a moving step
in local metres and seconds. Use a configured initial sensor value. For a
constant input over an interval, update the response by
`y1 = x + (y0 - x) exp(-dt/tau)`. Split at known input discontinuities.
Zero response time follows the current field immediately. Add bias, seeded
noise and quantization in that order. Reject negative time constants.

**B.** Add a live input alongside the existing
[trace workload](../../src/ardora/applications/maritime/MarineObservationSource.ned).
Make live, trace and periodic generation mutually exclusive. Reuse threshold,
batch and downstream expiry decisions. Charge for every acquisition,
including suppressed readings. Start with fixed stations. Treat
conductivity, temperature and depth (CTD) as an optional extension.
For the separate oxygen increment required by U29 B, round-trip a
versioned oxygen reading in mg/L, with sample time and identity, through the gateway. Reject wrong units and truncated values.
Temperature remains sufficient for U24, U26 and U29 A.

**Gate.** Use stations at 0, 10 and 20 m and a front starting at −10 m
moving at 1 m/s. Initialize all sensors at 12 °C with bias, noise and
quantization disabled. At and after passage change 12 °C to 16 °C. With 1 s
sampling from zero and an ideal sensor, first changed samples occur at 10,
20 and 30 s. With a 2 s time constant the first station reads
`16 - 4/e` °C at 12 s. Check the same samples through trace and live modes
using a separately calculated trace for each response time,
then lose one report deliberately. The sensor log must remain identical.
Record physical passage from the field, sensor detection at the first
reading at or above 14 °C and notification on first acceptance of such a
reading at the named receiver. Measure each delay from physical passage.
The slow sensor first crosses that threshold at the 12 s sample for station
one. Score measurement time and notification time separately. Run the
slow case with every sample reported. At 11 s the change already exceeds
1 °C, so a threshold reporter can suppress the 12 s crossing.

### U18 · Acoustic time synchronization

**A.** Reuse the [ranging clock experiment](../../showcases/underwaterranging/fusion.ini).
Expose local ticks and an estimated conversion to reference time. Keep the
configured oscillator rate inaccessible to the estimator. Start with fixed
peers and constant delay. Compare perfect, free-running and corrected clocks.

**B.** Implement the two phases of [TSHL](https://ant.isi.edu/~johnh/PAPERS/Syed05a.pdf).
Estimate skew from received beacons, then offset from a two-way exchange.
Specify the frame timestamp point, serialization delay, sample window,
minimum observations and estimate expiry. Send every message over the modem.

**Gate.** Start both clocks at zero with 1 µs nominal ticks and 1 ns
simulation resolution. Opposing ±20 ppm clocks separate by 144 ms in 3,600 s, within
tick rounding. In a separate fit test use an ideal reference and a
client initially 250 ms ahead with +20 ppm drift. Estimate both parameters
and check corrected timestamps on held-out beacons against a bound derived
from tick resolution and the fit. Compare the mapped receive time with
reference time at reception, including propagation. A rate-only correction
must fail.
Drop a refresh reply, withhold further exchanges and require the old
mapping to become unusable at expiry. With exact skew correction, repeat
the two-way exchange with the outbound path 20 ms longer than the return.
Check a 10 ms bias magnitude against the symmetric control after removing
known serialization and turnaround delays.
Defer mobile synchronization until changing delay can be distinguished from skew.

### U20 · Medium access

**A.** Add [DACAP](https://bpb-us-e1.wpmucdn.com/sites.northeastern.edu/dist/d/10834/files/2025/10/borja-commlet.pdf)
beside [Slotted FAMA](../../showcases/acousticfama/README.md). Derive the
request, clearance, warning, defer and retry transitions from the selected
paper. Specify local framing and timer ties. Test a hidden sender and a
lost control frame. Verify every transmission and timeout against a hand
timeline, including the warning boundary one tick before, at and after it.

**B.** Add an optional arrival-based schedule beside
[ideal TDMA](../../src/ardora/linklayer/acoustic/AcousticTdmaMac.ned).
Use U18 B clock estimates and measured or explicitly configured delay bounds.
Schedule synchronization traffic before the test pair. Take the pair's
time origin after both clocks have valid estimates. Use exact clocks for
the hand calculation, then repeat with estimated clocks and a guard that
covers the combined timing uncertainty.
Use a contention or reserved bootstrap interval for synchronization so
that losing synchronization cannot prevent reacquisition. Withhold
scheduled data while the estimate is invalid. Check that a successful
refresh restores service without duplicating a queued packet.

For 750 m and 150 m links at
1,500 m/s, starts at 0 and 400 ms give simultaneous first arrivals at
500 ms. Before the collision test, require each sender alone to reach
the receiver and compare the actual arrival times. Adjust link budgets
to prevent capture. Require overlapping arrivals in the collision control
and loss of at least one frame. Shift the second start by the first
frame duration plus guard and require both identities exactly once.
Compare fixed and adaptive guards at equal load.

### U21 · Routing around a connectivity void

**A.** Extend the [routing comparison](../../showcases/underwaterrouting/README.md)
with a topology where the only path to a buoy initially goes deeper.
Place source, first relay, second relay and buoy at horizontal offsets
0, 60, 120 and 180 m with depths 60, 80, 30 and 0 m. Adjacent ranges
are 63.25, 78.10 and 67.08 m to two decimals. Every non-adjacent
range exceeds 120 m. Use a deterministic reception profile that admits
only consecutive bidirectional links. Verify the received adjacency
matrix by isolated broadcasts, independently of the routing timers.
Set the hop budget to cover all three links and the depth-based routing
(DBR) range to cover at least 50 m.
Prove connectivity by flooding and show where depth-based routing stops.
Use an application-level UDP peer alongside
[UnderwaterForwarder](../../src/ardora/applications/underwaterrouting/UnderwaterForwarder.ned).

**B.** Implement a bounded [HydroCast](https://ic.kaist.ac.kr/publications/papers/noh2016hydrocast.pdf)
profile using Section V's local lower-depth-first recovery. Identify
the deeper relay as the route to a shallower exit, then resume normal
forwarding. Specify neighbour discovery, forwarding set selection, suppression,
dead-end detection and recovery state. Separate paper rules from local wire
choices. Include discovery traffic and stale neighbours.

**Gate.** On lossless links require one unique sink receipt via the deeper
hop. Remove the escape link and require bounded failure without loops.
In a fresh run enable the 60-to-30 m depth shortcut. Confirm the new
adjacency and require greedy progress without entering recovery. Measure recovery
time and transmissions per delivered sample against DBR and flooding.

### U23 · Passive acoustic monitoring

**A.** Add a band-limited event source and a hydrophone detector. Reuse
[receiver arrival and noise conventions](../../doc/project/domain/underwater-communication.md).
Compare window-average in-band power against a declared threshold in
watts. Log each transition from below to at or above threshold at the
window end in local time. Start below threshold. In single-event trials
convert window timestamps to the evaluator's time base and match at
most one trigger from **arrival at the hydrophone** through the end
of the received event plus one window. Use a known clock mapping for
scoring only. A 300 m path at 1,500 m/s shifts the interval by 200 ms.
Count unmatched triggers as false alarms. Only the evaluator uses known
arrival times. Treat communication as an acoustic contribution.
Repeat overlap with the event removed. Report triggers that also occur
in this control separately to expose ambiguous detections.
Specify how the detector blanks its own transmitter. Test silence, event
alone, traffic alone and overlap. Score missed and false detections separately.

**B.** Use U18 timestamps from at least four non-collinear hydrophones for
fixed-depth localization from arrival-time differences. Send detections to
a collector with clock mapping validity and detector window length.
Never infer arrival time from the report's delivery time. Require a
unique solution in the declared search area. For two paths differing by
150 m at 1,500 m/s check a 100 ms physical difference. Bound timestamp
error by window detection lag and clock error at both stations. For the
exact control use 10 ms windows aligned to both arrivals and sustained
equal-amplitude steps above threshold. Both triggers then lag arrival
by 10 ms. For unaligned arrivals, a partial first window can miss the
threshold. Allow up to two windows for a sustained step and score short
pulses separately. Test a known source geometry, ambiguous geometry, stale synchronization and missing
reports. Report unresolved events separately from position error. Species
classification and coherent array processing are later studies.

## Wave 2 · Improve delivery and scientific utility

### U19 · Acoustic receiver and modem adaptation

**A.** Keep [adaptive feedback](../../showcases/acousticchannels/FEEDBACK.md)
as the control. It already rejects stale and mismatched reports, including
late feedback from older attempts. The [transmitter](../../src/ardora/physicallayer/wireless/acousticthreshold/AcousticAdaptiveTransmitter.cc)
also checks age at transmission start. Add a policy that checks whether
the estimate will still be valid at predicted fast-frame reception end.
Use a configured one-way delay bound and the candidate's actual encoded
airtime. Preserve existing identity, lifetime and signal-quality rules.
For an accepted report that permits fast mode, select robust when
`age at start + fast airtime + delay bound >= lifetime`. Hold the first
report and next offer fixed. Move the lifetime one tick below, exactly
to and one tick above that sum, keeping it above start age throughout.
Expect robust, robust and fast for that decision with identical initial
report acceptance. Measure goodput and reverse airtime separately over
matched noise traces. Label the common clock and simulated attempt IDs
as ideal inputs.

**B.** Add one frequency-selective packet error profile for a declared
modulation, code rate and frame length. First pin an independent table
mapping per-band signal-to-noise-and-interference ratios to packet error
probability. Test equal mean power with flat and deeply faded bands against
distinct reference rows. Require complex gains or measured band powers
when phase matters. Scalar path powers alone cannot predict cancellation.
Use that qualified input for frequency selectivity,
then add path-specific Doppler only with independent reference outputs.
Test a single path, zero-gain echo, shifted interferer and invalid profile
length. Match flat-channel predictions to the [paired receiver](../../src/ardora/physicallayer/wireless/acousticper/AcousticPerReceiver.cc)
using the same flat reference curve and a declared tolerance. Draw once
per eligible whole-packet attempt with probability strictly between zero
and one. Draw nothing at the endpoints, on rejection or on repeat queries. Compare
coding layouts against [existing burst controls](../../showcases/acousticchannels/CODING.md).

Follow the [calibration limits](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md).
Publish synthetic sensitivity results independently. Require compatible
recordings, a held-out deployment and predeclared error limits before
claiming measured modem accuracy. Defer arrays and full waveform execution.

### U22 · Reliable object delivery

**A.** Retain [paced bulk segmentation](../../src/ardora/applications/maritime/MarineBulkObservation.cc)
as the control. Add a bounded sender window, receiver bitmap and explicit
acknowledgements on the reverse link. Start with a window of one, then
allow selective repeat. Retain the (source ID, object ID) key and common
creation time for all attempts. Allocate a fresh object ID per generation.
Index segments within that object, independent of record sequence. Bound
retry timers and expire at or after creation time plus maximum age.

The current sink clears assembly state on completion, conflict and checksum
failure. Retain an explicit terminal outcome and validated object metadata
until expiry in the reliable profile. Only verified completion permits a
success reply to a matching retry. Test conflicting metadata and corrupt
reassembly with a repeated final segment. Neither may elicit success.

**B.** Expose resumable missing-segment state for U28. Use a 600-byte
object, below the current 65,536-byte cap. Its three full 170-byte segments
and 90-byte tail each carry a 24-byte object header. Keep acknowledgement
bytes on a separate UDP port over the same half-duplex modem. Schedule
one bitmap reply after the burst. Bind replies to the object identity
and generation time, validate the index range and merge acknowledged
segments monotonically. Ignore delayed responses for another object.
A progress bitmap alone cannot confirm checksum-verified delivery.
Use a receive idle timer longer than the maximum arrival gap within
a burst, including losses, with a guard
covering turnaround and path uncertainty. If an entire burst is lost,
only the sender timeout can trigger recovery. Size the retry timeout for both directions and the
reply wait. Include a lost last segment so the reply timer must work
without seeing the end of the burst.

For the isolated four-segment test use a 150 m link at 1,500 m/s,
10 kbit/s in both directions, 100 ms preamble, 96 physical header bits,
23 MAC bytes, 256 B MTU and zero switching time. Space frame starts by
400 ms. A full segment takes 324 ms and the tail takes 260 ms. The
last bit arrives at 1.56 s relative to the first start. Reset a 1.5 s
idle timer at each received frame end. If all four arrive, expect a
reply start at 3.06 s. Cap the reply IPv4 datagram at 256 B, so the
reply ends at the sender by 3.4928 s. Start a 4 s sender timeout at
the first transmission of each burst. Recalculate these bounds for
other rates, window sizes or bearers.

With a four-segment window, drop segment 1 (zero-based). Require exact
reconstructed bytes and only that segment retried when feedback arrives
in time. In a separate run lose the final success reply. On timeout
retransmit the last outstanding segment as a completion probe. Require
a repeated success reply without duplicate delivery. Test arrival exactly at
object expiry. Neither a data retry nor a late reply may revive it. Test
expiry during interruption and memory exhaustion. Compare [CoAP Block2](https://www.rfc-editor.org/rfc/rfc7959.html)
and object erasure coding separately after the baseline works.

### U24 · Adaptive sampling and distributed estimation

**A.** Use U17 sensors. Keep per-acquisition energy fixed and give all
policies the same horizon and a cap above the maximum sample count.
Compare fixed sampling, fixed sampling with
threshold reporting, and variable sampling with minimum and maximum
intervals. Only the third varies the acquisition schedule. Drive it with measured
change and hysteresis. Log why each next sample was scheduled.

**B.** Send neighbour alerts over the network and reconstruct a front at
the buoy from accepted readings. Withhold an alert and verify that the
neighbour follows its local schedule. In the positive control, require an
alert to advance its next sample before any local change. Count the alert
and any extra acquisitions. For a concrete test, keep the neighbour
at 12 °C with samples due at 0 and 5 s. Deliver an alert at 2 s,
request an additional sample at 3 s and retain the 5 s sample. A
duplicate alert must not create another acquisition. Evaluate against a fixed space-time
grid independent of sampling. Start with nearest-station assignment,
breaking ties by source ID. Use the newest received sample by acquisition
time. Ignore future arrivals at each evaluation instant. Mark the
point uncovered at or beyond a fixed age limit or when absent. Deliver
the 10 s reading (16 °C) at 11 s, then the 9 s reading (12 °C) at 12 s. At that station with a 5 s limit, expect 16 °C at 12 s and an
uncovered point at 15 s. The late sample must neither overwrite the
value nor refresh its age. Compare error on the intersection of covered
points across policies. Report root mean square error on covered
points, uncovered fraction, detection delay and missed events. Include a
short event between samples and a constant field. Never assign zero error
to an unobserved point.

### U25 · Wake-up and energy harvesting

**A.** Compare [scheduled listening](../../showcases/acousticchannels/LISTENING.md)
with a low-power address detector controlling the main modem. Account for
both devices, startup, false triggers and missed calls. Reuse tone detection
where applicable. Require the main modem to stay asleep on a wrong
address. In separate trials after a valid wake, start the data preamble
at the receiver one tick before and one tick after readiness. For a
profile requiring the full preamble, require a miss then one delivery.
Include propagation in both arrival times.

**B.** Feed a bounded store from a piecewise constant harvesting trace.
Integrate at changes and capacity crossings. Record consumption, spill,
shutdown and restart thresholds. Starting from 5 J with capacity 6 J,
2 W input and 1 W load for 3 s must leave 6 J and spill 2 J. Remove input
at 3 s. With a 1 J shutdown threshold and no other loads, require
shutdown at 8 s. With zero off-state load, restore 2 W at 9 s and
require restart at the 3 J threshold at 10 s. Preserve the
non-harvesting control.

### U29 · Oceanographic data and quality

**A.** Convert a small NetCDF field following a pinned version of the
[CF conventions](https://cfconventions.org/) offline into U17 inputs.
Record source, licence, checksum, coordinate transform, depth sign, units,
calendar, missing values and validity interval as in the
[field data notes](../../showcases/field/data/README.md). Start with a
regular grid, multilinear spatial interpolation, linear time interpolation
and no extrapolation. Normalize coordinate order with values attached.
Require valid samples at every nonzero-weight corner. For missing input,
emit an explicit unavailable result and exclude it from the temperature
codec. Charge the attempted acquisition. After a gap, restart a lagged
sensor at the first valid input and flag that reset in the evaluation
log. Test interpolation with an ideal sensor. For a fixed lagged sensor
at a stationary site, integrate the piecewise linear input between knots or quantify the
approximation error against an independent reference. Test an
affine field at a cell centre, exact edges, reversed depth and missing corners.

**B.** Register station metadata at the gateway using a documented
[SensorML](https://www.ogc.org/standards/sensorml/) subset. For oxygen,
implement selected [QARTOD checks](https://cdn.ioos.noaa.gov/media/2017/12/qartod_dissolved_oxygen_manual.pdf)
with site thresholds recorded separately. Preserve raw readings and flags.
Replay a spike, a flat line and a gap with known sample cadence and
reporting of every sample. Use acquisition order with a bounded wait
for reordering. A gap at the gateway is missing data of unknown cause.
Use source logs only in the evaluator to distinguish absent measurements
from lost records. Never count either as a failed value check. Keep temperature-only import independently usable.

## Wave 3 · Interoperation

### U26 · Underwater network management

**A.** Draft a scope map for a buoy manager and submerged agent using
[ISO/IEC 30140-3](https://www.iso.org/standard/70767.html),
[30142](https://www.iso.org/standard/53262.html) and the
[underwater management information base](https://www.iso.org/standard/85500.html).
Check the monitoring example against [30143](https://www.iso.org/standard/53263.html).
Public abstracts establish scope only. The first deliverable is a
labelled ARDORA experiment with local object identifiers, access rights
and framing. Test a status read and a refused write to a read-only
object. Before claiming a standards profile, obtain the full texts
and map each supported object and operation to an edition and clause.
List unsupported objects explicitly.

**B.** Read U17 sensor status and change its sampling interval over acoustic
packets. Apply a valid update once, from the next sampling boundary. Echo
the transaction identifier and effective interval. Use monotonically
increasing command numbers per agent in the fixture. An exact repeat of
the latest command returns its cached result without rescheduling. Reject
older numbers and equal numbers with different content. At a sampling
instant process acquisition before a simultaneous command. With
acquisitions at 0, 5 and 10 s, accept a 2 s interval at 7 s, retain the
10 s acquisition and schedule the next at 12 s. Test a lost reply,
duplicate command, invalid interval and late superseded command. Compare
polling with event notifications by management bytes, stale state duration
and successful acquisitions. Verify the actual acquisition log.

### U27 · JANUS environmental request

**A.** Extend the [JANUS evidence profile](../../doc/project/evidence/protocol/janus/standards.md)
for ANEP-87 Edition A Version 2, Annex D, application 008-50, printed
pages D-32–D-34. Use Table XXV with Table I and the referenced Tables
XXVI–XXVII. Verify class 8, type 50 and schedule flag zero. Toggle the
BATHY and VELO request bits (29 and 32) independently. Pin raw fields
and distinguish unsupported local choices from malformed packets.

Use Table XXV for the 34-bit layout. The pseudo-XML on D-34 omits the
AIS Position Report at bit 26 and lists only 33 bits. Keep bit 26 in
place even when zero. Use a single-bit change there to check that WMO1
at bit 27 does not move. Record this interpretation in the evidence
profile and derive independent positive and negative vectors before
adding an opt-in packet version 4 Band A codec. Recompute the baseline
CRC when testing field changes. Test a bad CRC separately so a rejected
frame cannot stand in for an application-level rejection.

**B.** Transmit the request to a simulated offshore station and verify
the requested report selection at the peer. Keep baseline timing and
011-02 chat controls. Test unsupported selection and a corrupted baseline.
A decoded request is the endpoint of this increment. The illustrative
temperature and sound-speed reports do not define a general response
codec. Require separate response and modulation evidence for any wire
interoperability claim. A U17-backed local report may be demonstrated
separately with its transport explicitly identified.

### U28 · Interrupted multi-bearer transfers

**A.** Reuse [three-bearer probing](../../showcases/underwateroptical/THREE-BEARER.md)
and [optical tracking](../../showcases/underwateroptical/DYNAMIC-TRACKING.md).
[UnderwaterProbeApp](../../src/ardora/applications/underwater/UnderwaterProbeApp.ned)
is a separate UDP application. Extract its probe decision behind an
opt-in adapter for the reliable sender. Preserve the existing two-interface
observation source. The [bulk sender](../../src/ardora/applications/maritime/MarineBulkObservation.cc)
rejects adaptive bearer selection, so attach the adapter to the new U22
sender. Check both directions against interface MTUs and medium duration
limits. In particular, a full segment occupies 245 IPv4 bytes. At 100
kbit/s with 23 MAC bytes, 96 physical header bits and no preamble, it
needs 22.4 ms. Raise the [induction medium](../../showcases/underwateroptical/threebearer.ini)
limit from 20 ms to at least that duration in the new configuration.
Bind U22 state to a logical object across all three interfaces. Exchange
progress over the available link. Keep policies
independent of receiver state until feedback actually arrives.

**B.** Use U22's 600-byte object with a two-segment window. Send 0 and 1
optically, then close the optical window after their confirmation and
before the next paced offer. Resume
only the remaining segments acoustically. Repeat with lost confirmation,
late optical duplicates, induction fallback and expiry before reacquisition.
For lost confirmation, bound the wait and recheck progress over the new
link. Score receiver completion or expiry separately from sender timeout.
Require byte equality and one delivery whenever reception completes.
Compare against restart and acoustic-only transfer, including probes,
alignment time and vehicle energy where motion changes.

## Wave 4 · U30 Living Ocean Observatory

**A.** Add configurations and a checker alongside the
[existing capstone](../../showcases/maritimecapstone/). Use U17 stations,
U24 estimation and U25 power accounting. Give the buoy a separately
observed shore sink. Start with a synthetic front and deterministic packet
schedule. Use the U17 acoustic-to-wired path, fixed nodes, ideal
clocks and a non-contending schedule for the control. Use distinct
source IDs 1–3, the U17 positions and 41 every-sample reports per station.
Expand the numeric example to a three-host sensor vector with distinct
addresses on the buoy's acoustic subnet. Retain its wired egress and
`GlobalArp`.
Set `MarineObservationRecorder.relayModules` to the buoy application.
Compare sensor submission, radio transmission, gateway ingress, queue
admission, egress and shore receipt separately.

Use the existing [AcousticTdmaInterface](../../src/ardora/linklayer/acoustic/AcousticTdmaInterface.ned)
on all four acoustic interfaces. All stations sample at the same integer
seconds from 0 to 40. Configure 10 kbit/s, a 10 ms epoch, four 250 ms slots
per cycle and a 50 ms guard. Assign the stations slots 0, 1 and 2 in
source ID order and the buoy slot 3. Keep zero radio switching time.
The 10 ms offset lets all three records enter their MAC queues before
the first opportunity. This control is independent of U20.

The 69 B IPv4 datagram contains 28 B of IP/UDP headers and a 41 B
observation. With a 23 B MAC header, 96 physical header bits and a
100 ms preamble, it occupies 183.2 ms. Even the interface's 77 B MTU
fits the 200 ms usable slot at 189.6 ms. Use a 100 ms gateway service
interval. The inherited 1 kbit/s link and one-second gateway interval
cannot sustain three records per second.

Place the buoy over station 1 and all sensors at 150 m depth. For direct
paths at 1,500 m/s check starts at offsets 10, 260 and 510 ms in each
second using the radio transmission state vectors. Add each slant range
divided by sound speed and the frame duration to predict ingress. Check
non-overlap across cycles, zero overflow and 123 unique, byte-identical
shore receipts by 45 s. Decode the header timestamps and require the
original integer acquisition seconds. As a negative control put all
three senders in slot 0. Check simultaneous transmissions and loss at
the buoy with unchanged source submissions.

For the adaptive pair, use integer-second acquisition times at least
one second apart and report every acquisition in both arms. Disable neighbour alerts until
their airtime is separately budgeted. Use a record cap of 42 for both
arms so the U24 cap cannot affect the comparison.
Run the following pairs before combining effects. Change only the named
condition relative to the every-sample control. For the outage use gateway
availability `0s 10s 11s 45s`, an eight-record queue and disabled expiry.
Observe egress times directly. Final counts alone cannot detect this wait.

| Pair | Change one condition | Evidence that distinguishes the cause |
|---|---|---|
| Ideal / slow | Sensor response time | Same field crossing, later measured crossing |
| Full / suppressed | Every sample vs 1 °C threshold | Same 123 acquisitions, 123 vs 6 submissions |
| Delivered / lost | Drop station 1 sample 10 before buoy acceptance | Same submissions, 123 vs 122 unique buoy receipts |
| Connected / interrupted | Block gateway service from 10 s inclusive until 11 s exclusive | All three records sampled at 10 s leave at 11.0, 11.1 and 11.2 s. Both runs deliver 123 records ashore. |
| Awake / sleeping | Buoy receiver listening windows | Compare receipt identities and electrical energy over 45 s. Shift a window to miss the preamble of one named frame. |
| Fixed / adaptive | Sampling policy | Acquisition times, map error, uncovered area and energy |

Apply the listening windows only to the buoy. Keep the slotted MAC's
zero switching-time requirement. Test nonzero physical startup in U25
on the scheduled-listening fixture, independently of this TDMA control.

Demonstrate a missed notification with a separate threshold-only pair.
Drop station 1's only changed report. Its local log still crosses 14 °C
at 10 s but the buoy receives no crossing from that station by 45 s.
Report a miss, never a zero delay. Contrast with the every-sample loss
case, where sample 11 reveals the change one sample later.

Add optional comparisons one at a time for U18 clock drift, U19 feedback, U20 access,
U21 routing, U22 repair, U23 listening, U26 management, U27 requests or
U28 handover. Record the required package and use the smallest applicable
topology. Do not require all extensions to run the core comparison.

**B.** Use U29 A to replay a documented deployment. Select an input
with permission to redistribute a small offline extract. Keep the replay
within its validity interval, with enough coverage for multiple cycles. Retain the synthetic
oracle. Compare only against observations available independently of the
model inputs. If no independent observations exist, report replay behaviour
and coverage alone. Extend the run through multiple duty and energy cycles,
record peak memory and wall time, and check queue and timer bounds.

Deliver a standalone example, an event timeline from acquisition through
shore acceptance, a machine-readable results table, a reproduction command
and a short user guide explaining one missed event. Mark each parameter as
measured, specified, derived or selected for sensitivity analysis.

## Follow-on decisions

Keep the first comparisons small. Add R-MAC or UWAN-MAC if U25 shows
idle listening dominates, and packet trains if U20 control airtime dominates.
Compare VAPR or energy-aware DBR only after U21 distinguishes voids from
exhausted relays. Reserve MU-Sync for moving clocks and changing paths.
Evaluate optical or inductive charging separately from data handover.
For distributed mapping, compare a consensus estimator against U24 only
when local alerts and a central reconstruction have reproducible costs.
Require a sourced algorithm and a matched control for each extension.

## Verification and release

1. **Before each increment**, identify its [requirements](../../doc/project/requirement/scope.md),
   reproduce the closest control and retain the ARDORA and INET revisions,
   features, local changes, mode, configuration and seeds. For a standard or
   paper, map each supported behaviour to a clause, figure or algorithm and
   document additions. Resolve ambiguous transitions before claiming support.
2. **Implement and test separately.** Add a focused fixture under
   [tests/module](../../tests/module/) or [tests/protocol](../../tests/protocol/).
   Assert identity, time, state and observable bytes using an independent
   oracle. Perturb one expected value or suppress a required message and
   confirm the check fails. Exercise invalid input, exact boundaries and
   teardown. Include the legacy configuration with the new behaviour off.
3. **Run the relevant checks** using the [contribution workflow](../../doc/project/guide/contribute.md).
   Build each affected mode against matching INET. Run the new fixture with
   `MODE=debug tests/run-test <fixture>` and again in release with explicit
   checks. Run `make check-project`, `make check-models` and the affected
   [regression selections](../../tests/maritime/README.md). Run
   `make validation MODE=release` for receiver changes and add a dedicated
   comparison for new physics. Review changed baselines individually.
4. **Separate deterministic checks from research claims.** For stochastic
   comparisons freeze environmental traces, offered workloads where fixed,
   node placement and independent random streams by process. Pair runs by
   scenario seed. Choose replication count from a pilot and target precision
   before evaluating held-out runs. Report paired differences with 95%
   confidence intervals across independent runs. Keep outages and zero
   deliveries. Mark ratios with zero denominators undefined. State the
   observation horizon, deadline, warm-up and handling of unfinished work.
5. **Close each increment** with the runnable configuration, expected
   results, test logs, limitations and updates to the user guide, developer
   guide and [qualification register](../../doc/project/evidence/qualification.md).
   Record remaining uncertainty separately from passing checks. Keep optional
   research comparisons outside the required baseline.
