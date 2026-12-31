# Terrestrial AIS conformance campaign

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [AIS standards](../../protocol/ais/standards.md), [Coverage](coverage.md), [Direct review](../../../audit/direct-requirements/README.md)

The [behavioral review](behavior.md) follows the additional AIS decisions
through slot selection, radio timing, access and message fields. It lists
the assignment corrections, remaining limitations and repeater exclusion.

## Timing, access and radio checks

All 43 cases in the four fixtures below passed in release and debug
using OMNeT++ 6.5.0 and INET 4.8.0. The first 16 cases exercised the
terrestrial AIS model through `039b7aab`. The 27 speed and voyage cases
also exercised the corrections to speed conversion, direct UTC slot
budgets and static report scheduling described below.

The observers measure simulated radio departures, completions and peer
receptions. Hardware oscillator stability, analog power decay and modem
interoperability require separate evidence.

| Fixture | Runs | Comparison |
|---|---|---|
| [Absolute timing](../../../../../tests/protocol/ais/M13716AisAbsoluteTiming.test) | 0–1 | Direct and indirect UTC, loss and restoration of the shore source, transmission start and end on both bands |
| [Stuffed slot limits](../../../../../tests/protocol/ais/M13716AisStuffedSlotLimits.test) | 0–9 | Last encoded bit fitting each of five slot budgets and one bit beyond, including sender outcome and peer data |
| [Command integrity](../../../../../tests/protocol/ais/M13716AisCommandIntegrity.test) | 0–3 | Class A and Class B SO radio power and channel changes under intact and damaged regional commands |
| [Speed and voyage](../../../../../tests/protocol/ais/M13716AisSpeedAndVoyage.test) | 0–26 | Position intervals on both sides of each speed threshold and repeated static and voyage reports |

Run the following from the project root with matching INET and ARDORA
libraries built for each mode and the simulation environment active.

```bash
for mode in release debug; do
    MODE="$mode" tests/run-test --jobs 2 tests/protocol/ais/M13716Ais{AbsoluteTiming,StuffedSlotLimits,CommandIntegrity,SpeedAndVoyage}.test || exit 1
done
```

### Phase 2. Transmission error relative to UTC

Under M.1371-6 A2-3.1.2 a minute contains 2,250 slots. Setting the UTC
epoch to 7 ms makes a clock that uses simulation time zero as its origin
fail the test. For a radio start at simulation time *t* in seconds, the
observer rounds `(t + 0.007) × 2250 / 60` to the nearest integer *n*.
It then compares `|t + 0.007 − n × 60 / 2250|` with 52 µs for the shore
station and 104 µs for a synchronized Class A position report
(A2-3.2.2.8.3). The 1.2 km link contributes approximately 4 µs of delay
to the indirect clock. The comparison retains that delay.

The base goes silent from 96 to 170 s. A ship with direct UTC keeps state
0. Without direct UTC, the ship starts with a 6 ms local phase, follows
the shore source in state 1, falls back to state 3 and reacquires state
1. The observer requires at least two position reports in each of three
windows, before 96 s, from 140 to 170 s and from 190 to 229 s. The UTC
error limit applies to indirect reports in the first and last windows.
The check makes no assertion about UTC accuracy while the source is
unavailable. The experiment removes an external UTC source, leaving
loss of an onboard UTC input during operation open.

### Phase 3. Slot boundaries after bit stuffing

The shore application requests Message 8 at 132 s. A first fixed
allocation starts in absolute slot 5032 and a five-slot alternative
in slot 5048. Both repeat every 125 slots. Within each pair, the last
application octet changes the total number of inserted zeros by one.
The observer compares the radio start to the expected allocation and
checks every received octet. At five slots the longer packet must produce
`AIS_FRAME_TOO_LONG` and no transmission or peer delivery.

| First allocation | Application octets | Encoded bits fitting the first allocation | Encoded bits requiring the next allocation or refusal |
|---:|---:|---:|---:|
| 1 | 14 | 228 | 229 |
| 2 | 46 | 484 | 485 |
| 3 | 78 | 740 | 741 |
| 4 | 110 | 996 | 997 |
| 5 | 119 | 1252 | 1253 |

The budgets use 256 bits per slot, subtracting an eight-bit ramp, a
14-bit propagation allowance and six bits of timing margin once for
the whole burst. The encoded length already includes training, flags,
payload, frame check sequence and stuffed bits. This exercises the
model's selected fixed access policy for binary traffic under
A2-3.2.2.8 and A2-3.2.2.11. The five-slot result does not extend to
mobile random access.

### Phase 3. Retaining slots after a speed change

In [migration run 1](../../../../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test),
the Class B SO ship changes from five to fifteen seconds between
reports. The original check required one old allocation and three new
ones. On the corrected build two old allocations fit the new schedule,
one on each channel. Both had to be retained under the interpretation
of A2-3.3.5.5.2 used here.

The observer now reconstructs the possible nominal origins from the
old interval. For each origin it derives the four new selection windows
and checks channel alternation, retention of eligible old slots and
the announcements for missing allocations. A single origin must explain
all four phases. The existing recurrence, release and cadence checks
apply as well. This constrains the station's observable schedule without
depending on a particular random draw. All ten migration runs passed in
release and debug with this comparison. The final regression selection
also passed the six Class B SO fixtures, Class A entry and reporting,
Class B CS reporting, garbled slots and the three radio fixtures above
in both modes.

### Phase 4. Speed thresholds and periodic reports

At exactly two knots, the original Class B SO run produced a 32.16 s
gap between reports received at shore. The payload encoded 2.0 knots
correctly, yet the scheduler selected the 30 s regime. Multiplying the
speed in metres per second by 3,600 before dividing by 1,852 had rounded
the input to 2.0000000000000004 knots. Dividing by the speed of one
knot in metres per second preserves this boundary for the tested motion.

The vessel maintains a straight course for 1,120 s with a passive
shore station. Each cell gives the nominal interval in seconds for the
three speeds in order. At 14 knots the two range descriptions meet.
These checks record the model's choice of the lower band at equality.

| Knots | Class A, runs 0–8 | Class B SO, runs 9–17 | Class B CS, runs 18–26 |
|---|---|---|---|
| 1.9, 2.0, 2.1 | 10, 10, 10 | 180, 180, 30 | 180, 180, 30 |
| 13.9, 14.0, 14.1 | 10, 10, 6 | 30, 30, 15 | 30, 30, 15 |
| 22.9, 23.0, 23.1 | 6, 6, 2 | 15, 15, 5 | 15, 15, 15 |

From 240 s onward the observer checks the speed in tenths of a knot,
the message type and length, and the fixed carrier-sense communication
state in Message 18. It compares each consecutive interval with the
nominal rate, allowing for slot selection and rounding.

Run 14 (14.1 knots) exposed a second problem. With the speed
conversion corrected, the station still rejected Message 18 at 953.920 s,
leaving a 31.093 s gap. The encoded frame needed 229 bits, one above the
ordinary 228-bit budget. Direct UTC requires an eight-bit ramp, fourteen
bits for propagation and four for timing, leaving 230 encoded bits in
one 256-bit slot. Applying that budget to the SO sender restored the
missing transmission. The test measures received duration independently,
subtracts the ramp, and checks that the receiver records the long burst
as decoded in one slot with no spill into the following slot.

Run 17 (23.1 knots) originally produced two gaps of 6.187 and 7.413 s,
each containing a Message 24 transmission. At a nominal five seconds
these exceeded the selection window. The revised scheduler bounds the
announced static slot by the next position report and leaves one slot
to switch channels. The observer matches the increment in Message 18
to the received Message 24A on the same channel, then checks the
guard slot before the next position report on the opposite channel.
The timing check applies the same window whether or not a static
report intervenes.

At each Class A speed the observer requires three 424-bit Message 5
reports containing the vessel name and destination.
The first delay and subsequent gaps must lie between 360 and 365 s.
The five seconds of scheduling allowance are a fixture bound. These
cases exclude congestion, turns, assignments and requests for updates.

### Phase 5. Measuring GMSK from the complex envelope

The [envelope fixture](../../../../../tests/unit/AisGmskEnvelope_1.test)
uses a single change of level to measure the transmitter in isolation.
At steady level, Gaussian minimum shift keying (GMSK) advances or retards
phase by π times the modulation index per bit. In the transition, the
difference between successive phase increments recovers the shape of
the Gaussian filter. Dividing its value half a bit from the center by
the peak cancels the normalization.

For that ratio *r*, the bandwidth–time product is
`sqrt(−2 ln(2) ln(r)) / π`. Both polarities at 16, 20 and 64 samples per
bit yielded 0.4 for transmit bandwidth–time product and 0.5 for modulation
index in release and debug. A temporary release control using 0.41 for
the expected product failed at the bandwidth comparison. The numerical
tolerances check this deterministic calculation. They do not specify
equipment tolerances. Receiver filtering, analog ramps and RF spectral
masks require separate observations.

#### Receiver calibration filter

The [offline filter check](../../../../../audit/standards/check_ais_filters.py)
measures the taps used to build the packet receiver's calibration data.
Run `python3 -B audit/standards/check_ais_filters.py` with NumPy and SciPy.
For each filter, find the first positive frequency where squared gain
falls to one half of its DC value. Normalizing frequency by the bit rate
gives the bandwidth–time product directly. At 16 and 32 samples per bit
the transmit crossing lay between 0.399902 and 0.400147 and the receive
crossing between 0.500000 and 0.500245. The check allows two frequency
bins of 1/4096 each for sampling and truncation. These are numerical
bounds for the reference filters in M.1371-6 Table 3, not RF tolerances.

For each of three held-out payloads the software receiver ran 128 trials
at each of two signal-to-noise ratios in a 25 kHz channel. The seeds were
5930, 5931 and 5932 for Messages 1, 5 and 18 respectively. At 10 dB all
384 trials recovered the wanted frame. At 0 dB the training lock counts
were 114, 112 and 113 but exact recoveries were only 7, 0 and 4.
No noise-only trial acquired training. The simulation uses fitted packet
probabilities. The offline result leaves I2P-030 partial because there is
no independent filter measurement on a live receiver.

### Phases 4 and 5. Control effects and radio boundaries

At 497 s the vessel receives a base report. Four seconds later the same
source sends regional Message 22. In the damaged control, inverting the
last nine encoded levels changes only the final logical checksum bit
and preserves the closing flag. Each damaged case produces one rejection
and no delivered regional command at that instant. An intact replacement
at 961 s restores the default bands and high power.

| Condition | Frequencies in MHz | Class A | Class B SO |
|---|---|---:|---:|
| Initial, damaged command or restored defaults | 161.975 and 162.025 | 12.5 W | 5 W |
| Intact regional command | 156.625 and 156.725 | 1 W | 1 W |

Both profiles must transmit position reports on each band in all three
periods. The observer checks the scalar transmission model's selected
power and the low-power indicator in each position payload. This covers
the Message 22 branch of A2-2.12 and the channel and power effects of a
CRC failure under A2-3.2.3. Manual power selection, region lifetime
expiry and CRC effects on other commands remain open.

The timing fixture separately checks 25 kHz bandwidth at both default
frequencies, the eight-bit ramp and the duration of the entire encoded
burst at 9,600 bit/s. It matches each radio end signal to its original
transmission and requires each base and Class A position burst to end
within one slot. These checks cover the simulation's discrete power
events. The scalar model cannot establish the analog attack and decay
envelope or the ±1.5 dB equipment tolerance.

## Message support by role

This table is a static inspection of the [decoder](../../../../../src/ardora/linklayer/ais/AisMessageSerializer.cc),
[report planner](../../../../../src/ardora/linklayer/ais/AisMacReports.cc),
[shore commands](../../../../../src/ardora/linklayer/ais/AisMacShore.cc),
[receive path](../../../../../src/ardora/linklayer/ais/AisMac.cc),
[service handler](../../../../../src/ardora/linklayer/ais/AisMacApplications.cc)
and [socket](../../../../../src/ardora/linklayer/ais/AisSocket.cc).
It distinguishes reachable code from the executed checks above.
Transmission excludes arbitrary scripted injection. A means Class A,
SO means self-organizing Class B and CS means carrier-sense Class B.
Shore denotes the configured base station.

A successful decode produces a local `reportReceived` observation.
Reception describes further handling at the station. A dash in the
socket column means there is no dedicated incoming payload callback.
The optional [vessel tracker](../../../../../src/ardora/applications/ais/AisVesselTracker.cc)
consumes reports 1–3, 5, 18 and 24 independently of the socket.
Delivery requires a bound socket, a valid span and the correct destination
for addressed traffic. CS service delivery is limited to one slot.

| ID | Transmission | Reception | Decode | Socket delivery |
|---:|---|---|---|---|
| 1 | A autonomous | Position and slot state | Typed | — |
| 2 | A assigned | Position and slot state | Typed | — |
| 3 | A entry, incremental access or reply | Position and incremental reservations | Typed | — |
| 4 | Shore periodic or reply | Base identification, position and timing | Typed | — |
| 5 | A static, voyage or reply | Report and tracking | Typed | — |
| 6 | A, SO, shore | Address check and Message 7 except CS | Typed | Addressed except CS |
| 7 | Automatic reply to 6 | Matches outstanding request | Typed | Completion only |
| 8 | A, SO, shore | Broadcast | Typed | Binary, optional for CS |
| 9 | No aircraft originator | Unsupported | None | — |
| 10 | Shore command | Addressed inquiry, A and SO can reply | Typed | — |
| 11 | A and SO solicited reply | Position and timing | Typed | — |
| 12 | A, SO, CS, shore | Address check and Message 13 | Typed | Addressed safety |
| 13 | Automatic reply to 12 | Matches outstanding request | Typed | Completion only |
| 14 | A, SO, shore | Broadcast | Typed | Safety |
| 15 | Shore command | Selected addressed interrogation replies | Typed | — |
| 16 | Shore command | A and SO assignments | Typed | — |
| 17 | No originator | Unsupported | None | — |
| 18 | SO and CS | Class B position and slot state | Typed | — |
| 19 | No originator | Unsupported | None | — |
| 20 | Shore reservation | Slot protection | Typed | — |
| 21 | Shore aid broadcast | Broadcast | Envelope | Aid body |
| 22 | Shore command | Regional or addressed channel changes | Typed | — |
| 23 | Shore command | Group selection, assignment or quiet period | Typed | — |
| 24 | Class B parts A and B, Class A manufacturer data, selected replies | Report and tracking | Typed | — |
| 25 | No native originator | Report only | Envelope | — |
| 26 | No native originator | Report only | Envelope | — |
| 27 | No originator | Unsupported | None | — |

Envelope decoding preserves the body and checks selected length and
header constraints. It does not interpret every application field.
The matrix leaves approval of these role selections against Annex 7
Table 44 and Class B restrictions to the applicability review.

## Additional access and message regressions

The following 14 existing fixtures passed 252 cases in each build
before the changes identified by the speed sweep. Each name links to
the executable stimulus and verdict. The counts include seeded sweeps.

| Fixture | Runs | Observation |
|---|---|---|
| [Class A entry](../../../../../tests/protocol/ais/M13716AisClassAEntry.test) | 0–19 | Both channels carry Message 3 chains with the advertised increments and a terminal zero before continuous reporting. |
| [Entry selection](../../../../../tests/protocol/ais/M13716AisEntrySelection.test) | 0–155 | Controlled draws include the two ends of the candidate interval and every candidate index on each channel. |
| [Exact assignment](../../../../../tests/protocol/ais/M13716AisExactSlotAssignment.test) | 0 | A new assignment takes over an existing slot and the ship retires superseded reservations. |
| [Assignment expiry](../../../../../tests/protocol/ais/M13716AisAssignmentExpiry.test) | 0–63 | The randomized assignment lifetime and return to autonomous operation satisfy the fixture bounds. |
| [Class A precedence](../../../../../tests/protocol/ais/M13716AisClassAAssignmentPrecedence.test) | 0 | A slower explicit assignment preserves the faster autonomous cadence. |
| [Class B SO assignment](../../../../../tests/protocol/ais/M13716AisClassBSoAssignment.test) | 0 | The radio follows a Message 16 assignment across a speed and course change. |
| [Class B CS quiet period](../../../../../tests/protocol/ais/M13716AisClassBCsAssignmentQuiet.test) | 0 | A repeated relative rate with a new quiet period suppresses transmissions temporarily. |
| [Restored cadence](../../../../../tests/protocol/ais/M13716AisPostAssignmentCadence.test) | 0 | The ship returns from five-second to ten-second reporting. |
| [Overlapping reservations](../../../../../tests/protocol/ais/M13716AisOverlappingSlotRelease.test) | 0 | One holder's release leaves the other holder's reservation intact. |
| [Slot release](../../../../../tests/protocol/ais/M13716AisSlotRelease.test) | 0–1 | A second reservation from the same sender changes whether the released slot can be reused. |
| [Unused slot aging](../../../../../tests/protocol/ais/M13716AisUnusedSlotAging.test) | 0 | The radio avoids advertised slots through three unused frames and then uses the released opportunity. |
| [Shore assignments](../../../../../tests/protocol/ais/M13716AisShoreAssignments.test) | 0 | A radio command changes the reporting rate until timeout. |
| [VHF framing](../../../../../tests/protocol/ais/M13716AisVhfFraming.test) | 0 | Literal levels constrain both training phases, flag boundaries, bit order and checksum rejection. |
| [Payload encoding](../../../../../tests/protocol/ais/M13716AisPayloadEncoding.test) | 0 | Independent octets constrain ID, source identity, field placement and selected signed and unavailable values. |

## Follow-up on Class A entry and steady reporting

All 20 [Class A entry cases](../../../../../tests/protocol/ais/M13716AisClassAEntry.test)
passed again in release and debug. The observer follows each nonzero
Message 3 increment to the next departure on the same channel, then
checks the transition to recurring Message 1 reports. The longer cases
track the reservation countdown and the next report for an hour.

The peer cannot observe a nominal slot directly. It can infer the
range of possible origins consistent with each departure and check
whether the two channels admit origins one nominal increment apart.
That comparison covers six and thirty reports per minute. It allows
either physical channel to lead and leaves the lower rate limit open.
It also cannot establish IMO equipment qualification.

## Disposition of the direct review

The [original assessment](../../../audit/direct-requirements/assessment.csv)
groups decisions that share an observation. At the start of this batch
213 directly applicable AIS decisions remained in 45 groups after the
priority, UTC service, silent mode and garbled slot updates. Each key
below identifies a group by its first decision in that assessment.
Counts describe that starting set, so a group can include decisions
since linked to the catalog. The [live inventory](../../standard/inventory/README.md)
now accounts for all original direct decisions. The
[follow-up checks](../../../audit/campaign/ais-follow-up.csv) separate the
remaining verification work by decision. A check for one field cannot
settle all other decisions in its group.

| Group keys | Decisions | Evidence and remaining discriminator |
|---|---:|---|
| I1-008, I1-020, I1-098 | 12 | The speed sweep covers the conversion examples and adjacent tenths for three profiles. Force an occupied SO nominal slot and compare advertised replacement and actual departure at speed thresholds. |
| I1-009, I1-015 | 5 | The [silent mode experiments](results.md#silent-mode-and-utc-inquiries) cover a UTC request. Pair addressed and misaddressed polls with the supported service, then cross assignment, silence and polling with outstanding work. |
| I1-012 | 4 | The speed sweep covers three periodic Message 5 transmissions per Class A run. Static and voyage fields share the same report. Check how an update to either changes the next deadline and channel. |
| I1-099 | 3 | Both nominal center frequencies and 25 kHz widths were checked at the radio in both timing runs. |
| I2C-002, I2C-040, I2C-039 | 11 | Compare reservations with a queued broadcast during entry and a blocked same-channel target at the three-minute interval. |
| I2C-025, A7E-218, A7E-240 | 8 | No dedicated repeater or aircraft profile is selected. Determine whether a presentation interface must let the operator change the data terminal availability flag and expose it at the peer. |
| I2C-027, I2C-062 | 6 | An assignment took over a held slot. For an invalidated candidate, check each replacement remains inside the initial interval. |
| I2C-053, I2C-059 | 12 | Run 17 confirms a scheduled static announcement. Exercise random-access decisions immediately below, at and above the draw threshold with up to 150 candidates. Correlate each draw with a radio start or deferral. |
| I2C-074 | 5 | The fixed allocation checks cover one to five slots. Still compare shore versus mobile authority at indices 0 and 2249 with extreme increments. |
| I2C-094, I2C-099, I2C-101, I2C-092 | 32 | Entry and expiry runs constrain nominal intervals and releases. Force fractional spacing, both timeout endpoints and successive channel-origin changes. |
| I2O-006, I2O-032, I2O-045 | 21 | Compare startup with a concealed competing announcement, count-only submessages and both directions of a cadence change through held reservations. |
| I2O-080, I2O-106 | 9 | Extend literal identity edges and compare the communication-state field with each actual access method. |
| I2D-001, I2D-054, A7L-062 | 28 | Radio start, eight-bit ramp, encoded data interval and end were checked for ordinary Class A and shore bursts. Extend to carrier-sense reports and independently measure analog power decay. |
| I2D-002, I2D-024 | 10 | The offset-grid experiment checks minute alignment and recovery. Force consecutive observations at slots 2249 and 0 during an anchor change. |
| I2D-059, I2D-067 | 8 | Releasing one holder preserved an overlapping lease. Restart during an active lease and verify that stale allocations no longer exclude a candidate. |
| I2D-077, A6-084 | 5 | Separate demodulator lock from logical decoding with independently varied phase and timing. Decode the first carrier-sense NRZI transition directly. |
| I2D-085 | 3 | Paired vectors cover each fixed slot boundary, the one-bit overflow and refusal beyond five slots. Actual propagation over the maximum distance remains open. |
| I2D-109, I2P-089 | 7 | Command integrity checks channel and nominal power changes. For I2P-089, measure link occupancy and detection separately from power control. |
| A7E-152, A7E-153, A7E-191 | 8 | Compare an independently surveyed WGS 84 point and signed extrema. Move the base around the distance cutoff while retaining a valid command. Complete six-bit text coverage. |
| A7E-243, A7L-059, A7L-061 | 16 | Exercise asymmetric dimensions and towing status, then switch the integrity source and compare raw self-organizing and carrier-sense communication states. |
