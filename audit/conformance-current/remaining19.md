# Follow-up on the 19 partial requirements

**Four of the 19 requirements now have direct evidence for the
remaining comparison.** A06 covers RF termination, A23 Class B SO
slot selection, A56 the shared mobile allowance and V07 the priority
order for ASM access. The [requirements ledger](requirements.csv)
records 156 covered requirements and 15 partial ones out of 178.
The other seven comprise six outside the selected profile and one
requiring licensed source text.

| Remaining work | Requirements |
|---|---|
| P2 | B15, B20, V11, V55 |
| P3 | A09, A47, B05, B23, V18, V22, V24, V42, V47, V62 |
| Additional profile | V64 |

The baseline is `66e240c6`. The selection contains seven P2 items,
eleven P3 items and the V64 profile decision. This review keeps the
black-box evidence separate from changes to the model.

## V18 • Queued ASM traffic

M.2092-2 Annex 3 §6.4 recommends MITDMA for additional queued
messages. Section 7.4 permits chaining. Table 27 associates a session
with a presentation interface transaction, and Table 20 counts down
the remaining transmissions in its chain. Two independent 65-byte
transactions each carry a separate application identifier. Each
uses two blocks. Their quiet time starts after the second block
(§5.3.1). An already completed chain cannot start a new selection
interval during quiet time. A cross-transaction reservation is a
stronger test than the requirement to allocate further transmissions
using MITDMA. Retain the stricter probe and distinguish it from the
recurring case, where both requests can be queued before the first
transmission.

## AIS implementation investigation

The baseline application interface supported Message 12 addressed
safety text and Message 8 broadcasts. It had no request or wire type
for safety broadcast Message 14. The new interface uses the existing
broadcast scheduler, slot allowance and completion callback. It adds
a separate receive callback and Table 61 six-bit text encoding.
The socket treats trailing `@` characters as padding. Fixture 102
sends the same single-slot safety text before and after the application
sockets close. Both Class B CS stations receive the first safety text
even though only one opts into binary broadcasts. Passive observers
still see the second frame. Table 42 makes Class B CS reception of
Message 14 optional. Class B CS transmission remains outside this service.

## What the fixtures establish

### AIS

* **A23.** Fixture 104 runs 23–28 submit Message 14 from a Class B SO
  vessel. The test compares candidate sets, excludes reservations, checks
  the correct completion callback and reads the text at the receiving
  station when the sender transmits. The recommendation permits using
  the current slot if no free candidate remains. A refusal with a small
  set is a profile choice.
* **A56.** Fixture 383 runs 4 and 5 send 40 characters in two slots alongside
  Messages 6, 8 and 12. The Class A and B SO senders reach 20 slots,
  refuse another safety request, then resume after rollover. For MMSI
  244001001 the text `???0` followed by 102 letters T produces 740
  encoded levels. Adding eight ramp bits and 20 buffer bits fills three
  slots exactly. Changing the fourth character to `?` adds one stuffed
  bit. Both senders reject that request and the longer controls.
  A shore socket checks both delivered texts and the source. The sender
  also rejects empty, lowercase, embedded-NUL and 162-character requests.
  These rejection paths exercise the service API. Fixture 144 compares
  literal payloads for all four octet fill lengths and 161 characters.
* **A06.** Fixture 109 checks the received ITDMA announcements and the
  interval from 6676 to 6823. In run 21 only 6749 and 6750 are free.
  The mobile sender declines to cross its allowance boundary. Run 20
  admits four possible starts and requires the actual burst to end by
  180 seconds. The mobile refusal is a scheduling policy.

  Fixture 105 run 21 provides the positive crossing. The shore station
  announces five slots starting at 6748 in Message 20. The fixed
  synchronization report moves to slot 30 to avoid a competing
  commitment. A socket requests 161 characters at 178 s. The scheduler
  selects the advertised block. The radio starts at 179.946667 s and
  finishes at approximately 180.058438 s, before slot 6753 begins at
  180.08 s. The receiver checks the 1073-bit-time duration and exact
  text. Run 20 uses the same text away from rollover.
* **A47.** Fixture 382 run 9 adds 8192 to the maximum encoded increment
  of 8191. The receiver protects slots 20882–20884 and transmits at
  20885. A scripted source supplies the announcement. Autonomous
  selection of this extreme increment remains open.
* **A09.** Fixture 134 reads the 24 training levels and opening flag
  from the radio packet, including the opposite training phase in run
  9. The scalar radio exposes timing, power, bandwidth and encoded bits.
  Independent GMSK phase samples remain unavailable.

### Bundle Protocol

* **B05.** Fixture 353 compares payload lengths 0, 1, 23 and 24 at the
  CBOR length boundary. A five-field block with CRC type zero returns
  unsupported. Types one and two require a sixth field. Its omission
  is malformed. RFC 9171 §4.3.2 permits the five-field structure.
* **B15.** Fixture 166 runs 25–28 keep the Hop Count at 23 with limit
  24. A damaged checksum prevents retention, forwarding, delivery and
  reporting even when a deletion report was requested and enabled.
  The controls with the request clear or reporting disabled keep the report
  destination and status-time settings. Reception reporting is disabled.
  The relay counts one refusal for each damaged case and no deletion
  reports when reporting is enabled. The intact control is retained
  before contact and forwarded with
  count 24. The test cannot distinguish an internal deletion for reason
  8 from an early discard without a deletion record.
* **B20.** Fixture 355 holds two bundles with the same source and
  creation time. Releasing sequence zero preserves both duplicate
  markers and the full bytes of sequence one. The markers expire at
  3001 and 3002 ms. Separate records do not establish removal of two
  independent retention constraints on the same bundle.
* **B23.** Fixture 353 checks whole and fragmented subjects with timed
  and untimed reason-8 reports. It also checks that a combined report
  with inconsistent time presence cannot become a single assertion.
  A subject has one status-time flag. The separate all-timed and
  all-untimed combinations exercise that rule. The current profile
  cannot represent combined assertions or reason 8.

### VDES

* **V07.** Fixture 246 runs 18–22 combine an upper-band terrestrial
  arrival, two AIS reservations received by the equipment and a
  scripted map of ASM channel availability. The fixture disables
  frame-start bulletin protection to isolate the terrestrial occupancy
  rule. It omits slot 2253 because the equipment can claim it at frame
  start. The probe checks the tiers just before access, then verifies
  actual RF time, channel, successful completion and receiver delivery.

  | Fully free starts | Last tier needed to reach eight | Transmitted slot |
  |---:|---|---:|
  | 8 | 1, all channels clear | 2255 |
  | 7 | 2, terrestrial data present | 2250 |
  | 6 | 3, other ASM channel busy | 2254 |
  | 5 | 4, one reusable AIS booking | 2252 |
  | 4 | 5, two reusable AIS bookings | 2251 |

  In the last three runs a controlled draw declines slot 2250. The
  next admitted slot then distinguishes the lower tiers. The comparison
  covers their ordering under controlled availability. The separate
  live RATDMA tests supply the over-the-air ASM reservations.
* **V11.** Fixture 241 run 7 receives two more complete chains after
  reassembly. One repeats the completed source, session and payload
  with the same reservation increment. The other changes source.
  All four additional radio blocks must arrive and only the fresh
  source delivers another payload. This demonstrates source tracking
  after completion within the same minute. Run 8 repeats the pair
  after the first local transmission in the next UTC frame. Both
  sources now deliver. This result is consistent with frame-scoped
  duplicate suppression. It cannot establish a longer-lived directory.
* **V18.** Fixture 240 runs 3 and 4 queue two recurring requests with
  different application IDs before access. The first transmission
  announces the second 300 slots later. Both coding choices must
  deliver the two messages and complete both requests. Fixture 236
  runs 2 and 3 instead observe separate finite chains. The strict
  cross-transaction comparisons fail for both coding choices. The
  controls for independent chains pass. Neither strict result is
  included in the native pass count.
* **V22.** Fixture 230 matches request identities and the received
  repeat indicator in addition to the complete encapsulated bits and
  propagation-adjusted delivery time. The clock starts at a socket
  request. An automatic repeater would have to start that clock at
  reception of the original AIS frame.
* **V24 and V62.** Fixture 263 varies the two nibbles of the Table 74
  quality byte independently. It checks ship identity, capability and
  the decoded quality byte against the input, then damages the quality
  or capability without updating the checksum. Fixture 264 run 5
  confirms that an ordinary terminal still reports 0x20 at 5 W.
  Runs 3 and 4 inject simplified-terminal responses with 0x21.
  This leaves autonomous simplified-terminal reporting and the
  remaining VDE layouts open.
* **V42.** Fixture 286 checks that the request is submitted one tick
  before activation and that the draw has not yet occurred when
  submission returns. The first draw occurs at activation. The
  trace cannot date construction of the underlying candidate list.
* **V47.** Fixture 254 checks the DC interval between guards for
  lengths 1, 5, 90 and 91 in six consecutive subframes for each
  pair. Fixture 259 sends 12 bursts on either side of the final
  legal five-slot access across two minutes. It compares calculated
  arrivals and the resource map. Actual satellite admission on
  custom schedules remains open.
* **V64.** Fixture 403 repeats all 45 synthetic combinations of active
  sources and frequency offsets with a fixed complex disturbance.
  The same disturbance alone must yield no detections. No receiver
  sensitivity threshold follows from this control. The overlapping
  radio reception still exposes two codes without four identities.

### V55 • Power and interference

The [earlier reception comparison](review7.md)
uses a 12.5 W Link 28 transmitter and a 100 kHz channel. Fixture 331
checks both parameters at transmission. It obtains the slant range
from the transmitter and the arrival at the monitor. The local
vertical points along the x axis in this geometry.

For isotropic radiation with power distributed uniformly over the
channel, flux in 4 kHz is the transmitted power times 4/100 divided
by the area of a sphere at that range. The table uses decibels
relative to one watt per square metre in 4 kHz. M.2092-2 Annex 1
§2.1 gives the applicable mask.

| Horizontal range | Elevation | Calculated flux | Mask | Margin |
|---|---:|---:|---:|---:|
| 1 km | 89.95° | −135.59 | −131.00 | 4.58 dB |
| 10 km | 89.52° | −135.59 | −131.05 | 4.54 dB |

Even below the mask in this calculation, the 1.6 µW terrestrial
signal at 1 km and the 160 µW signal at 10 km each lose all 89
frames during co-channel operation. Both deliver 89 with separation
or with the satellite silent. The 12.5 W terrestrial controls deliver
89 in all three configurations. The low powers bracket a receiver
transition. They do not specify a protected service level. A general
harmful-interference conclusion would require that criterion and a
spectral and antenna model applicable to the deployment.

## Independent review and execution

A separate test-only review covered the AIS, VDES and Bundle Protocol
changes. It checked the selected run ranges, stimuli and observations
against M.1371-6, M.2092-2 and RFC 9171. Implementation inspection was
separate. The review led to the opposite-phase training check, explicit
callback checks, received reservation witnesses, independent decoding
of the quality byte and the intact below-limit Hop Count control.

The [fixture inventory](tests.csv) identifies each test and selector.
The [comparison ledger](expansion.csv) records the remaining limits.
The scoped checks use exceptions or output comparisons in both builds.

| Separate comparison | Debug | Release |
|---|---:|---:|
| A23 Class B SO reuse, Messages 6, 8, 12 and 14 | 4/4 | 4/4 |
| V18 recurring queue with and without coding | 2/2 | 2/2 |
| V18 finite queue, cross-transaction reservation | 0/2 | 0/2 |
| V18 finite queue, separate chains after quiet time | 2/2 | 2/2 |
| A02 expiry comparisons and packet creation controls | 6/6 | 6/6 |
| V42 last candidate near and far from shore | 2/2 | 2/2 |
| Supplemental DTN contact and TLS cases | 19/19 | 19/19 |

To reproduce the three V18 outcomes in either build, set `MODE` to
`debug` or `release` and run the following from the repository root.
The second command is the strict comparison. Replace `coded` with
`uncoded` for the other coding choice.

```sh
export MODE=debug
audit/conformance-current/check-boundary V18-recurring-coded
audit/conformance-current/check-boundary V18-coded
audit/conformance-current/check-boundary V18-coded --observed
```

Both libraries were rebuilt with Message 14 support. All 404 tracked
native fixtures passed separately in debug and release. A pass required
a zero exit status, the named test result, aggregate success and zero
skips. Fixtures affected by subsequent helper edits were rerun. The
inventory contains 20 edited test files. Other fixtures use the same
headers, so the complete replay matters.

The isolated project checks passed, including the fixture inventory,
standards archive pins and manual checks. These establish reproducibility
of the reviewed selection. They do not convert the 15 partial results
into conformance claims.
