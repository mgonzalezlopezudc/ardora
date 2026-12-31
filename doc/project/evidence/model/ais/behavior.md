# AIS behavior under test

The [follow-up table](../../../audit/campaign/ais-follow-up.csv) covers
128 decisions. Of these, 72 have verified observations in the stated
profile, 48 have partial evidence and eight fall outside the modeled roles.
The [ledger](../../../audit/campaign/observations.csv) identifies the
fixtures and selections. A partial observation leaves the rest of the
proposed comparison open.

## Can a shore command move ordinary reports onto channels 75 or 76?

Before the correction, the station accepted a Message 22 pair containing
a frequency reserved for Message 27. In both builds, cases 7 and 9 of
[M13716AisShoreChannelManagement](../../../../../tests/protocol/ais/M13716AisShoreChannelManagement.test)
observed ordinary position traffic at 156.825 MHz. Cases 6 and 8 detected
the retune on the companion channel before observing the restricted leg.

The station now rejects the entire pair when either leg names channel 75
or 76, including their 1075 and 1076 designators. This preserves the
existing region. In all four cases the ship received the command and
continued reporting on both nominal frequencies. A valid regional pair
still retuned the ship. The test addresses I2N-007 for ordinary traffic
and leaves Message 27 generation outside its scope.

## What does an acknowledgment prove?

In [AisServiceFrames](../../../../../tests/protocol/ais/AisServiceFrames.test)
case 4, a Class B CS receiver acknowledged a two-slot safety message
without delivering it to the application. In case 5 the application
received the shorter text, including the requested sequence, destination
and message type. Case 6 omitted the valid request and observed neither
a transmission nor a delivery. That control completes I1-011. The [drill service](qualification.md#application-receipts)
adds a distinct processing receipt for I2N-158 and A7E-278.

The [fixture ledger](coverage.md) also distinguishes the first Class A
manufacturer report from its next daily transmission. Five cases meet
the startup deadline. One recurrence per case cannot establish long-term
drift. Similarly, the measured Class B CS Message 18 burst fits one
period after sensing, but A6-184 covers other autonomous reports too.

## What changes a ship’s choice of slot?

A ship that hears a reservation can still select the advertised slot.
Under ITU-R M.1371-6 Annex 2 §3.1.6, a reservation from beyond 120 nautical
miles counts as free. A closer mobile can instead qualify for intentional
reuse. To distinguish these outcomes, the
[range fixture](../../../../../tests/protocol/ais/M13716AisReservationRange.test)
keeps the emitter ten metres from the ship and changes the coordinates
in its reports. Eight other mobile reservations with unavailable positions
exclude slots 2252 through 2259. Only slot 2251 can carry the first report.

| Run | Initial reported distance | Later update | Candidate at 2251 | Shore receives the ship |
|---|---|---|---|---|
| 0 | Unknown | None | Excluded | No |
| 1 | 119.90 NM | None | Reuse, priority 2 | Yes |
| 2 | 120.08 NM | None | Free, priority 0 | Yes |
| 3 | 119.90 NM | Same identity moves beyond 120 NM | Free, priority 0 | Yes |
| 4 | 120.08 NM | Same identity moves inside 120 NM | Reuse, priority 2 | Yes |
| 5 | 119.90 NM | Another identity reports beyond 120 NM | Reuse, priority 2 | Yes |

The two priorities lead to the same departure time, so observing only
the radio would miss the distinction. The test compares the complete
candidate set with the actual transmission and shore reception. The two
latitudes bracket the cutoff on the model sphere. Equality at exactly
120 NM remains untested.

During the initial listen-only minute the ship receives two advertised
bursts in slots 2175 and 2178. It also decodes a peer in 2252 immediately
after the potential departure. This checks reception after release even
when the ship used 2251. The separate local-reservations experiment moves
the selected slot by changing which reservations the ship hears.

## AIS nominal slots and assigned reporting rates

ITU-R M.1371-6 Table 16 derives the nominal increment (NI) by dividing
2,250 slots per minute by the desired number of reports. The nominal slot
is the centre of the candidate interval. A station may transmit in
another slot within ±0.1 NI. For one transmit channel, the first used slot
is the nominal start (NSS), and successive centres are NSS + n × NI.

### Single-channel positions (I2C-093)

Tables 74–75 permit Message 23 to suspend transmission on one channel
while keeping the reporting interval on the other. The fixture obtains a
decoded Message 4 before the same base sends Message 23 with mode 1
or mode 2, the Class A station selector and a ten-second interval. The
vessel decodes that command before its first transmit opportunity.
Each run observes six decoded Message 2 radio bursts on the commanded
channel in the first frame after startup. For each of the last five
bursts, the observer correlates the actual departure with the selection
and checks both bounds of the 75-slot window around NSS + n × 375.

On the original scheduler both single-channel modes selected 2277, 2653, 3045,
3433, 3817 and 4208. The 38-slot candidate windows included
2652–2689 for the second report, where Table 16 gives 2615–2689
from NSS 2277. The sixth departure was 56 slots after its nominal centre
at 4152, outside the 37-slot integer radius. The test begins with
Message 23 already in effect and does not cover changing modes after
a vessel has established leases, varying the NSS independently,
or the next frame.

### Message 16 assignment (I2C-101, I2C-103 and I2C-104)

M.1371-6 Table 44, Message 2 note (9), calls for SOTDMA access
with a Message 16 report-rate assignment and SOTDMA communication state
with an exact-slot assignment. Annex 7 §3.14 and Table 65 give the
encodings. Increment zero interprets the offset as reports per ten minutes,
in multiples of 20 from 20 through 600. Increment 6 assigns recurring
opportunities exactly 45 slots apart.

- A Message 16 requesting 600 reports per ten minutes ought to sustain
  a 37.5-slot nominal grid (Table 16 notes 1 and 4). The test
  uses integer half-slots to test every consecutive Message 2 departure
  in the 90-second observation window against a single grid origin.
  The original scheduler sent 57 reports in the frame from slot 4500
  through 6749, with consecutive gaps of 37–41 slots and a residual
  spread of 297 half-slots. Any common 37.5-slot grid permits a spread
  of at most 15 half-slots. The fixture checks channel alternation and
  validates the slot-number submessage where the decoded SOTDMA timeout
  selects that field.
- An explicit assignment with code 6 and offset 90 produced 50 scheduled
  Message 2 departures over one full recurrence, starting on the band
  that carried the decoded command and alternating bands every 45 slots.
  The test requires positive SOTDMA timeouts and checks slot-number
  submessages when the timeout selects that field. It ignores separate
  zero-state releases of obsolete autonomous leases.
- A Message 16 requesting 20 reports per ten minutes gave an anchored
  vessel with a slower autonomous cadence two scheduled Message 2
  departures in UTC frame 2, with alternating frequencies. This confirms
  the two-per-minute Message 16 case. It does not test a different
  assignment mechanism or competing rate/speed changes.

The literal citation in Table 16 note (3) remains defective. Table 61
defines the Message 14 safety broadcast payload. In M.1371-5, notes (3)
and (4) both pointed to Annex 8 Table 46, whose Message 2 note (9)
describes the same assignment modes as M.1371-6 Table 44 note (9).
M.1371-6 Table 65 independently establishes the Message 16 minimum,
so there is primary support for the tested Class A interpretation
without treating the historical citation as an official correction.

Both new tests rejected the previous scheduler in release. The assignment
test measured a spread of 297 half-slots against a limit of 15, and the
single-channel test found 38 candidates where it expected 75. Two effects
combined. The scheduler searched forward from the nominal centre and then
advanced from the actual departure. Each late selection could shift every
following report.

The revised Class A scheduler advances the centre independently of the
selected slot. It rounds the two edges inward, preserves the half-slot
phase and reuses an existing reservation inside the interval. At expiry
it converts the centre to the opening of the window for autonomous entry.
A two-slot voyage report also has to finish in time to change channel
before the next position report. The assignment-expiry fixture checks
this return to autonomous operation over 64 seeds.

## Expiring AIS reporting-interval change anchor

For an autonomous station changing its reporting interval, ITU-R M.1371-6 Annex 2
§3.3.5.5.1 (PDF p. 45) recommends retaining its next allocated transmit slot if the
timeout reaches zero. The station can announce SOTDMA timeout one (Table 18, PDF p.
50) or set the ITDMA keep bit (Table 13, PDF p. 33). The latter reserves the
current slot for the next frame independently of the increment, which announces a
future transmission.

The fixture uses same-seed Class A controls to establish expiry at the exact same
transmitter, channel and absolute slot as the corresponding speed-change cases. In
each pair, the passive peer first decodes SOTDMA timeout one 2,250 slots earlier.
The controls then decode timeout zero and a renewal offset at the anchor, and the
old slot is absent one frame later.

| Runs | Seed | Channel A absolute slot | Control | Rate change |
|---|---:|---:|---|---|
| 0–1 | 9 | 12009 | Message 1, timeout zero, offset 2242 | 2 s to 10 s. Message 1, timeout one, same slot at 14259. |
| 2–3 | 3 | 12012 | Message 1, timeout zero, offset 2256 | 10 s to 2 s. Message 3, keep bit set, increment 137 used, same slot at 14262. |

The fixture checks the selected reporting cadence after the migration frame. This
evidence covers both retention forms in the tested autonomous Class A scenario with
direct UTC. Other station profiles, congested environments and indirect timing were
outside this fixture.

Release and debug each passed all four selected runs. The native harness required
the four-run success summary and returned exit status zero in both modes. Logs are
`anchor-release.log` and `anchor-debug.log`. Fixture SHA-256 is
`465b64514cfea7fccff829dcafadc63c7ccdea2dfb54b1d97bbe834ea50e7616`.

## Deck reference and repeater boundaries

In the [deck reference test](../../../../../tests/protocol/ais/M13716AisDeckReference.test),
a Class A ship sails north, east and south. Position reports on either
side of each received Message 5 identify the heading. The forward distance
remains 81 m, the aft distance 19 m, and the port and starboard distances
7 and 13 m. A7E-252 remains partial because the input already encodes the
four offsets. This observation checks that the heading changes without
permuting them. It cannot establish the reference location on a real hull.

I2O-112 concerns a received message retransmitted using fixed access.
M.1371-6 Annex 2 §§4.6.2 and 4.6.2.1 require a simplex repeater to select
new slots and adapt relevant communication state. The
[station profiles](../../../../../src/ardora/linklayer/ais/AisMac.ned)
provide vessel and shore operation. The VDES relay case instead
encapsulates the original payload in ASM Message 0 on an ASM frequency.
That exchange cannot establish same-channel AIS retransmission. The
follow-up therefore records the same profile boundary as I2O-109.

## Random and fixed access

The access fixtures verified 21 decisions within their tested profiles and
provided partial evidence for four more. The repeater exclusion above
applies even when a base originates a report with communication state.

**Random access.** In the four-candidate trials a shore command sent on
the first draw at 25% but waited when the draw exceeded 25%. A second
draw of 50% then succeeded. When a peer claimed slot 4954 after the first
rejection, the candidate set admitted 4953 while retaining 4955 and 4956.
A separate command at frame index 2200 included slot 6850, index 100
of the next frame, in its candidate set and excluded 6851.

The production state object reached a final threshold of 100% for every
starting count from 4 to 150. At 150 this took 149 rejections.
The increment of 100/150 percentage points agrees with the formula in
M.1371-6 Table 14 but falls below the printed minimum of one (I2C-073).
The deficit and threshold expose the effects of a restart and early
rejections, while the private counter and a fresh draw after restarting
remain unobserved (I2C-071 and I2C-072). For I2C-066, run 5 of candidate
maintenance starts Message 5 with only one candidate. Some peer positions
are unavailable, so a fully located congestion case is still needed to
separate this result from the position exception in A2-3.3.1.2.

**Fixed access.** With identical reservation settings the Class A vessel
sent position reports while only the base advertised blocks. The vessel
decoded recurring Message 4 reports at index 30 and Message 20 blocks
at indices 0 and 2249. Changing the increment from zero to 1125 added
an advertised start halfway through the frame. The next test checks the first
increment beyond the limit. Before the correction, the station started
normally with an increment of 1126. Its parser used the maximum value of
the eleven-bit Message 20 field, 2047. Table 15 limits a locally scheduled
increment to half a frame, or 1125 slots. The corrected configuration
check rejects 1126 and preserves the wire format. A separate control rejects
a six-slot block. The socket tests exercise four- and five-slot bursts,
including a refusal when adjacent blocks would have to be combined.

## Slot timing and framing

The `M13716AisSlotEnvelope` fixture checks shore Message 4 departures at slots
2248, 2249, 0 and 1 in separate runs. Each selected departure must recur at the
next UTC minute, with the grid displaced from simulation time by 7 ms. The two
boundary checks per run and the slot duration follow from 2250 slots per minute and
9600 bits/s. This checks external scheduling against the slot indices supplied to
the base. It does not read an internal slot counter or enumerate every slot on each
band. M13716AisAbsoluteTiming separately checks both bands and a common grid for
Class A and base transmissions with direct or relayed UTC, including restoration
after withdrawal. The peers start together.

The sample comparison reads the sign of mid-symbol phase increments at 16 samples
per bit, then checks every level, alternating training, both flags, stuffing, HDLC
residue and submitted payload bytes. The initial low NRZI reference is a
transmitter convention. Without that reference, the first training bit cannot be
inferred from received levels alone. Each run requires a Class B CS Message 18 and
matches at least two base payloads byte for byte upon delivery. The packet
comparison uses the common payload serializer, so independent verification of field
semantics remains separate. The model uses a three-bit ramp for Class B CS and
eight for shore. The corresponding references are ITU-R M.1371-6 Annex 6
§§4.2.1.4–5 and Annex 2 §§3.1.2, 3.1.4 and 3.2.2.8–10, including Figure 8.

The modeled end is the end of the transmitted sample sequence. Real stabilization,
oscillator stability, residual carrier decay and fallback synchronization from the
flag remain outside the selected scopes. I2D-100 remains partial because these
observations stop short of an exact slot-edge termination. For I2D-001 the framing
fixture rejects every single-level corruption of a reference packet and a wrong
FCS. An allocated payload with a deliberately altered data bit and unchanged FCS
still needs a peer rejection test. Training recognition in I2D-077 is limited to
the decoder and excludes clock acquisition under drift.

Cases 0–2 each require an unstuffed default report. Case 3 selects MMSI 004194303
and a roughly 437.2 km free-space path. At the configured 299792458 m/s this
introduces 14 bit times. A report containing four inserted zeros must arrive with
its end at bit time 250, leaving six of the original 256. This isolates a timing
allowance. It makes no claim about realistic maritime reach, the standard's rounded
distance equivalence, actual jitter tolerance or binary and safety traffic.

## Message fields

The Message 5 fixture compares 13 sets of vessel fields in each data terminal
equipment (DTE) state, testing 26 complete 53-octet images in both directions. Each
paired image changes only the DTE bit. The test uses unconditional `AIS_CHECK`
exceptions and a completion marker. The reference is ITU-R M.1371-6, Annex 7,
Tables 50–51 and Figure 38 (physical PDF page 117, printed page 115). The fixture
takes the independent dimension octets from the 9/9/6/6 layout and checks the four
decoded distances separately.

### Interpretation

* A7E-192 verifies consecutive periodic Message 4 transmissions before, during and
  after faster reporting. A7E-191 covers UTC date, time and approximate position on
  received Message 11 only. Check both message types across midnight next. A7E-152
  uses a WGS 84 reference at 52° N, 4.5° E and a 1,200 m displacement. Its
  tolerances of fewer than 100 longitude and 10,000 latitude field units cannot
  establish single-unit accuracy at a surveyed point.
* For A7E-193, reservation runs 8 and 9 vary the same base latitude between 53.98°
  and 54.02° with a receiver near 52° N. They check decoded Message 4 coordinates,
  eligible candidate slots and actual RF entry. Group assignment run 6 checks an
  in-region recipient outside 120 NM and nearer recipients on the same command.
  Repeat Message 23 with the same recipient immediately on either side of the
  limit.
* For A7E-240 and A7E-242, DTE zero yields a decoded report with dteUnavailable
  false and one yields true. Application interpretation of keyboard/display
  capability, notification and scheduling independence remain open. The vessel
  tracker reads the ship type without consuming the flag.
* A7E-243–247 and A7E-256 cover the configured wire values. Reserved assignments
  25, 47 and 96 receive no category in the test. Code 86 carries a 30 × 10 m
  control, a 120 × 10 m combination ahead and a 30 × 22 m combination alongside.
  The fixture supplies these words, so category selection, prevention of reserved
  assignments and physical composition remain open.
* A7E-249 and A7E-255 verify the asymmetric fields and order for prepacked inputs.
  A7E-250–251 cover both maxima and the immediately smaller codes. A7E-253–254
  distinguish unavailable reference and unavailable dimensions. `AisReporting.cc`
  passes a single configured dimensions word to the message. There is no physical
  metre input for testing 512 m or 64 m saturation, nor a separate indication of
  which measurements are known. The [heading comparison](#deck-reference-and-repeater-boundaries)
  exercises those packed fields on a turning vessel.
* I1-063 covers periodic dynamic and static cadences and separate changes of ship
  type and destination. Compare position intervals in the same runs as those
  changes before claiming independence.
* A7L-059 covers literal Message 18 vectors with accuracy true and RAIM both
  default and active. EPFS-driven changes remain open. A7L-060 covers ITDMA target
  slots and SOTDMA release, leaving positive SOTDMA timeout prediction open.

## Reproduce the comparisons

Use the paired OMNeT++ 6.5.0 and INET 4.8.0 builds described in the
[campaign guide](../../../audit/campaign/README.md). The 39 fixtures
supporting these observations select 384 runs per mode. Count each
fixture once even when several decisions share it. From the project root
in the active simulation environment, run the following in Bash.

```bash
fixtures=(
    tests/protocol/ais/M13716AisDeckReference.test
    tests/protocol/ais/M13716AisExpiringAnchor.test
    tests/protocol/ais/M13716AisNominalAssignment.test
    tests/protocol/ais/M13716AisNominalSingleChannel.test
    tests/module/AisShoreReservationInvalid_1.test
    tests/module/AisShoreReservationInvalid_2.test
    tests/protocol/ais/AisFleetContention.test
    tests/protocol/ais/M13716AisAbsoluteTiming.test
    tests/protocol/ais/M13716AisAddressedService.test
    tests/protocol/ais/M13716AisAutonomousReservationMigration.test
    tests/protocol/ais/M13716AisBinary8Fatdma.test
    tests/protocol/ais/M13716AisBinary8MultiSlotRatdma.test
    tests/protocol/ais/M13716AisClassAAnchorDrag.test
    tests/protocol/ais/M13716AisClassACourseRecovery.test
    tests/protocol/ais/M13716AisClassAEntry.test
    tests/protocol/ais/M13716AisClassAReporting.test
    tests/protocol/ais/M13716AisClassAStaticReport.test
    tests/protocol/ais/M13716AisClassBCsSensing.test
    tests/protocol/ais/M13716AisClassBSoCourseChange.test
    tests/protocol/ais/M13716AisClassBSoReporting.test
    tests/protocol/ais/M13716AisExactSlotAssignment.test
    tests/protocol/ais/M13716AisFatdmaAccess.test
    tests/protocol/ais/M13716AisGarbledSlot.test
    tests/protocol/ais/M13716AisGroupAssignmentSelectors.test
    tests/protocol/ais/M13716AisInterrogation.test
    tests/protocol/ais/M13716AisLocalReservations.test
    tests/protocol/ais/M13716AisMessage5Vessel.test
    tests/protocol/ais/M13716AisPayloadEncoding.test
    tests/protocol/ais/M13716AisPendingShoreReservation.test
    tests/protocol/ais/M13716AisRatdmaAccess.test
    tests/protocol/ais/M13716AisRatdmaCandidateMaintenance.test
    tests/protocol/ais/M13716AisRatdmaState.test
    tests/protocol/ais/M13716AisReservationRange.test
    tests/protocol/ais/M13716AisShoreSynchronization.test
    tests/protocol/ais/M13716AisSlotEnvelope.test
    tests/protocol/ais/M13716AisSotdmaReselection.test
    tests/protocol/ais/M13716AisSpeedAndVoyage.test
    tests/protocol/ais/M13716AisUtcService.test
    tests/protocol/ais/M13716AisVhfFraming.test
)
for mode in release debug; do
    MODE=$mode tests/run-test --jobs 3 "${fixtures[@]}" || exit 1
done
```

## Which group schedules can a shore station send?

M.1371-6 Table 75 reserves Message 23 interval codes 12 through 15.
The receiver already ignored these codes, but the shore command loader
accepted all four. Before the correction, each case in
[AisReservedGroupInterval_1](../../../../../tests/module/AisReservedGroupInterval_1.test)
completed initialization in both builds. The loader now rejects each
command and identifies its interval code. The receiver still accepts
the wire format so that it can ignore an unsupported assignment.

The [group selector cases](../../../../../tests/protocol/ais/M13716AisGroupAssignmentSelectors.test)
confirm that valid commands still reach the selected ships. Station type 10
has a different purpose. Under M.1371-6 A7-3.21 it defines the area
for satellite Message 27 control. The terrestrial profile excludes
that service, so A7L-168 through A7L-170 fall outside its scope.
A satellite profile would need to show that only a Message 4 from
the controlling base restarts the three-minute area timer.
