# Follow-up on the seven conformance priorities

**V47 is covered for the selected pair A schedules. A47 has three
reproducible timing failures.** Of 178 requirements, 163 are covered
within scope, eight have partial evidence, six are outside the profile
and one requires licensed text. The eight remaining partial items are
B20, V11, V55, A47, V22, V24, A09 and V64.

This black-box review starts at `ceec3bec`. The evidence comes from native
tests, their helpers and the local standards. The review excludes ARDORA
implementation source. The [previous report](remaining9.md) records the
starting coverage and first-bulletin diagnosis.

## 1. V47 and custom satellite admission

The board sent over the radio advertises a different pair A layout.
The changes from DSCH to DC and DC to ASC each cost one extra slot.
The final RAC to downlink change still requires its own guard.
This leaves 177 random access slots starting at subframe offset 542.
The [selection test](../../tests/protocol/vdes/M20922VdeSatRacDraw.test)
forces 37 draw positions and checks the actual start and delivery.
The first 35 opportunities begin at absolute slots 2882 through 3052
in steps of five. The next two begin at 3602 and 3607.

### Downlink before uplink

In an exploratory two-ship run, simultaneous requests put an uplink
request and a paging response in the same slot. The subsequent data
transfers used different subframes. That run could not test ordering.

[DownlinkSession](../../tests/protocol/vdes/M20922VdeSatDownlinkSession.test)
runs 5 and 6 start a transfer to ship two at 64 s. Ship one requests
an uplink at 90 s, after the paging response. Both need data channels
in the subframe starting at slot 3780.

| Pair A | Downlink slot, with 2 ms lead | Uplink slots | Delivered |
|---|---:|---|---|
| Default | 3900 | 4260–4262 | 1,900 bytes down, 170 bytes up |
| Custom | 3901 | 4262–4264 | 1,900 bytes down, 170 bytes up |

The test checks all fragment start times and both reassembled payloads.
Section A5-3.6 recommends downlink first. The exact slots reflect the
configured allocator and seed. A different compliant allocation could
require a new regression expectation. Together with the complete
[slot map](../../tests/protocol/vdes/M20922VdeSatChannelPairs.test)
and [guard probes](../../tests/protocol/vdes/M20922VdeSatGuardSlots.test),
these observations close V47 for the two selected schedules.

## 2. B20 and deletion

The most useful distinction is between deletion and reporting.
RFC 9171 §5.5 requires deletion when age exceeds lifetime. Section
5.10 recommends a deletion report when enabled and requested. Section
5 leaves the decision to the bundle protocol agent even then. The
absence of a report in case 13 is a permitted local choice.

* [TrafficPared](../../tests/protocol/dtn/BundleTrafficPared.test)
  cases 14, 12 and 13 supply ages of 1,999, 2,000 and 2,001 ms
  against a 2,000 ms lifetime. The first two lead to reports with
  distinct deletion times. The last is refused without a report.
* [ScheduledRetention](../../tests/protocol/dtn/BundleScheduledRetention.test)
  cases 2–4 sample the subject one simulation tick before and after
  12.001 s. The forwarding record, expiry and scheduled snapshot
  disappear together. The returned report in case 3 has an independent
  wire comparison. These three views describe one forwarding obligation.
* [Reassembly](../../tests/protocol/dtn/BundleReassembly.test)
  cases 22–24 compete for one incomplete-bundle slot. At lifetime
  equality the original suffix still occupies the slot. At 2.002 s
  another bundle can use it and deliver `ABCDE` after gap closure.

A temporary relay had a local registration and a route to that service.
The incomplete local fragment produced no forwarding entry or stored
forwarding deadline at 299 ms. The experiment could not establish two
independent retention constraints on the same subject. Their removal
and the order of report generation remain open.

## 3. V11 and startup

[CandidateRules](../../tests/protocol/vdes/M20922VdesAisAsmCandidateRules.test)
runs 13–16 vary two reported shore latitudes in all four orders while
the real transmitter stays 200 m away. At longitude 4.5°, latitudes
53.98° and 54.02° place the shore station on opposite sides of 120 NM
from the ship at 52°. Both Message 4 reports precede the Message 20
reservation during startup. At 60.001 s the last reported position
determines whether slot 2284 is excluded or reusable. Both neighbors
remain free. [NetworkEntry](../../tests/protocol/vdes/M20922AsmNetworkEntry.test)
separately checks startup silence and actual addressed transmission.
A sender ignoring the position tier when choosing its first transmission
could still pass these separate checks.

## 4. V55 and interference

The [interference test](../../tests/protocol/vdes/M20922VdesSharedInterference.test)
holds slant range at 1,200 km and uses a vertical dipole. M.2092-2
§A6-4 refers to the protection mask in §A1-2.1. The test checks received
power against free-space loss and dipole gain. It estimates central
4 kHz flux by dividing received power by the isotropic effective
aperture and scaling by 4/72. This retains the receive pattern and
assumes white chips at the Table 10 rate of 72 kchip/s.

| Elevation | Estimated dBW/m² in 4 kHz | Mask limit | Co-channel frames received | Separated / satellite data off |
|---:|---:|---:|---:|---:|
| 30° | −133.65 | −144.20 | 0/89 | 89/89 each |
| 50° | −136.24 | −139.35 | 0/89 | 89/89 each |
| 65° | −139.88 | −133.50 | 0/89 | 89/89 each |
| 80° | −147.61 | −132.00 | 0/89 | 89/89 each |

The two above-limit stimuli are deliberate controls. The near-threshold
terrestrial receiver loses frames even at the two lower estimated fluxes.
Passing this regression verifies the modeled outcomes. A measured
spectrum and a protected terrestrial service scenario would be needed
to establish protection.

## 5. A47 and V22

### A47. Announced and actual AIS transmissions

[ClassAReporting](../../tests/protocol/ais/M13716AisClassAReporting.test)
checks each Message 3 departure against its report, radio frequency and
communication state. For an anchored vessel reporting every three minutes
on alternating channels, the next transmission on the same channel is
about 13,500 slots later. M.1371-6 Table 20 encodes this as the 13-bit
increment plus 8,192 for allocation code 5. The comparison allows one
simulation tick for rounding. A wrong announcement can lead a listening
ship to protect the wrong slot. The timing discrepancy is reproducible
with high confidence. Its effect on another ship was not measured.

The original shore exchange passes. In an exploratory longer exchange
with the shore present, five of 20 comparisons were late by 8–15 slots.
Removing the shore station left six late transmissions. External traffic
is therefore unnecessary to reproduce the mismatch. The test cannot
identify the implementation cause.

| Isolated seed | Run | Matches | Late by, in slots |
|---:|---:|---:|---|
| 0 | 2 | 2/5 | 11, 10, 8 |
| 1 | 3 | 3/5 | 6, 9 |
| 2 | 1 | 5/5 | None |
| 3 | 4 | 4/5 | 9 |

Runs 0 and 1 are the regular positive controls. The other three runs
are separate strict checks. For example, from the repository root run

```sh
MODE=release audit/conformance-current/check-boundary A47-seed0
MODE=release audit/conformance-current/check-boundary A47-seed0 --observed
```

The first requires all five announcements to match. The second requires
a mismatch. Substitute `A47-seed1` or `A47-seed3` for the other seeds.
The existing scripted extreme offsets check recipient behavior.
Autonomous use of the maximum offset is outside this cadence.

### V22. AIS reception followed by ASM transmission

[BroadcastDelivery](../../tests/protocol/vdes/M20922AsmBroadcastDelivery.test)
run 5 starts with two real AIS Message 8 receptions on opposite channels.
The fixture passes the received application identifier and bytes to the
ASM socket. It compares all inner bits, the Message 0 header, the first
eligible radio slot and delivery timing. The original source and the
ASM sender share an identifier. A replacement of that identity would
escape detection. Automatic repetition, clearing a communication state
on a message that carries one, and presentation-interface output remain
unverified.

## 6. V24 and independent packet layouts

The [terrestrial vectors](../../tests/protocol/vdes/M20922VdeTerFrameBoundaries.test)
cover a full continuation and a shorter final bulletin fragment
(Tables 45 and 46). The independent bytes distinguish the two-octet
version from the fragment number and the last payload octet from padding.
The [satellite vectors](../../tests/protocol/vdes/M20922VdeSatModes.test)
encode fresh objects and separately decode the independent input.

* Table 76 uses four different records, including a broadcast ship ID
  and channel 255 for no resource. Channel quality stays zero.
* Tables 77–79 use asymmetric counts and indices including 0x0102
  and upper endpoints. The test checks the source, destination,
  satellite, session and every payload octet on Links 21, 25 and 28.

These checks cover the sampled layouts and values. Nonzero quality
values in the four allocation records and additional terrestrial control
fields still need independent vectors.

## 7. A09 and V64 at the waveform boundary

### A09. Modulation and packet reception

The [framing](../../tests/protocol/ais/M13716AisVhfFraming.test) and
[reception](../../tests/protocol/ais/M13716AisGmskReception.test)
fixtures provide independent bit levels, timing, damage controls and
packet outcomes. A scalar radio does not supply the changing phase of
a Gaussian minimum shift keying (GMSK) waveform. Verifying modulation
would require transmitted complex samples aligned with the training
sequence and an independent reference using the same input bits.

Running `python3 tests/protocol/ais/generate_gmsk_reference.py --reuse`
validated the saved reference. At the exact sensitivity diagnostic
with full overlap, the saved waveform packet error rate was 0.2896 and
the model estimate was 0.0012. This diagnostic is outside the pass
criterion. Reusing the saved trials provides no new transmitter samples.

### V64. Detection of overlapping satellite signals

The [detector test](../../tests/unit/VdeSatBulletinDetector_1.test)
locates four synthetic preambles across a 25-bin frequency search.
The [radio test](../../tests/protocol/vdes/M20922VdeSatTraining.test)
uses real transmitters. Cases 10–14 exchange SS0 and SS1, including
an all-SS1 control. Removing the sole transmitter of a code must
clear its bit. Every isolated bulletin must arrive with the right bytes.

A temporary release observation counted successful overlapping payloads
in each of runs 3–14. All twelve runs delivered 0 of 2 in the paired
burst and 0 of 4 in the four-way burst. The test deliberately accepts
future improvements in payload recovery.

Section A6-5 addresses signal detection, conditional on modulation and
coding. A code mask can show that SS0 and SS1 are present while one
or more transmitters using each code remain undetected. Payload
delivery is a separate, stronger outcome. A receiver observation
distinguishing four simultaneous arrivals by code, delay and frequency
would close the detection gap.

## Independent review of the 25 fixtures

Three independent GPT 6.2 Sol reviewers at medium effort examined the bundle, AIS/ASM and
satellite/terrestrial fixtures. A GPT 6.1 Terra reviewer at high effort checked
the mixed-direction addition and the revised radio, position and
packet comparisons. The findings below use the final test code. No reviewer read ARDORA
implementation files.
The [fixture index](tests.csv) supplies paths, selectors and hashes.
Line numbers refer to the named test unless a helper is listed.

Each row describes a claim in **debug and release**. The checks throw
on failure in both modes. The separate A47 diagnostic checks require
an additional output marker. Within each requirement the rows are
complementary, except where a repeated observation is marked as
overlapping. An effective comparison can cover only part of a broader
requirement.

| Group | Requirement | Evidence | Verdict and boundary |
|---|---|---|---|
| 254a | V47 | 10–75 | Effective for six channel pairs, the complete default map, custom guards, admission boundaries and rollover. Map queries alone give indirect radio evidence. |
| 259a | V47 | Satellite helper, guard scenario, runs 0–8 | Effective for legal and overlapping probes, activation and the delivered sequence at the default boundary. |
| 394a | V47 | Satellite helper 845–874 | Effective for each default and custom draw, including RF time and payload. The ordinary draws check variation only. |
| 257a | V47 | Satellite helper 983–1008 | Effective for the recommended direction order. The exact schedule is a local regression check. |
| 168a | B20 | 65–116, 137–155 | Effective for the selected local indications and forwarding records. Indirect for a transmitted administrative bundle. |
| 169a | B20 | 93–108, 154–181, 279–284 | Effective for recovery of capacity. Indirect for deletion of a particular retained fragment. |
| 171a | B20 | Scheduled helper 178–209, 292–298 | Effective for the three observed views at expiry. Partial for all retention constraints. |
| 171b | B20 | 21–31, 62–73 | Effective for returned report bytes. A delayed creation before the next contact could pass. |
| 180a | B20 | 193–210, 240–278, 412–440 | Effective for age, reason and observed suppression. Local no-report behavior at ingress is discretionary. |
| 355a | B20 | 12–97 | Effective for the store API. Indirect for agent-wide release of retention constraints. |
| 241a | V11 | ASM helper 598–652, 815–865 | Effective for silence and first addressed RF behavior under the selected peer, age and channel controls. |
| 323a | V11 | Equipment helper 205–249, 631–647 | Effective for startup receptions and the position-dependent tier. Indirect for transmission. |
| 331a | V55 | Satellite helper 320–374, 1148–1182 | Effective for the scalar power and reception regression. Indirect for protection under the spectral mask. |
| 332a | V55 | Satellite helper 1304–1375 | Effective for selected grants and deferred radio use. An impaired terrestrial recipient could escape the scheduling checks. |
| 106a | A47 | 347–354, 523–581 | Effective for the selected incremental carrier. A candidate-map query alone gives indirect evidence of another ship's access. |
| 117a | A47 | 31–91, runs 0–1 | Effective for actual autonomous allocations on both channels and the shore control. |
| 117b | A47 | 79–95, runs 2–4 and check-boundary | Effective strict comparisons fail on three isolated seeds. Standalone diagnostic output does not enforce agreement. |
| 144a | A47 | 463–480 | Effective for packing selected ordinary and extended allocation fields. Indirect for scheduling. |
| 382a | A47 | 90–124, 150–199 | Effective for controlled receipt and competing access near the maximum. The transmitting peer is scripted. |
| 230a | V22 | ASM helper 370–394, 550–562, 682–721 | Effective for inner bits and timing after a fixture request. Partial for repetition because identity replacement could pass. |
| 398a | V24 | 54–182 | Effective for independent terrestrial blocks, including two messages in one block and both bulletin fragment types. |
| 263a | V24 | 40–68, Tables 73–80 vectors | Effective for sampled satellite headers and independent decoding. Zero quality fields cannot expose a quality-field swap. |
| 272a | V24 | 9–80 | Effective for six independent bulletin blocks. Control encoding does not establish control decoding. |
| 134a | A09 | 75–143 | Effective for radio levels and reception. Overlaps 161a and adds actual timing and delivery. |
| 161a | A09 | 26–61, 94–118 | Effective for literal frame comparisons. Strict damaged-training rejection is local policy. |
| 403a | V64 | 12–161 | Effective for chip-level detection on synthetic inputs. Indirect for integrated multi-source reception. |
| 404a | V64 | Satellite helper, training scenario, runs 0–14 | Effective for isolated payloads and code masks. Partial for simultaneous detection because two sources sharing a code can appear as one. |

The satellite, scheduled, ASM and equipment helpers are
[VdeSatBulletinTestSupport.h](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h),
[BundleScheduledTestSupport.h](../../tests/protocol/dtn/BundleScheduledTestSupport.h),
[AsmAccessTestSupport.h](../../tests/protocol/vdes/AsmAccessTestSupport.h)
and [EquipmentTestSupport.h](../../tests/protocol/vdes/EquipmentTestSupport.h).

## Verification

Two temporary release mutations failed at the intended comparisons.
Changing the fourth ship identifier by one failed Table 76 record 4.
Using the first position instead of the latest failed at 60.001 s
with tier 0 observed and tier 4 expected. Neither mutation remains
in the test suite.

| Selection | Debug | Release |
|---|---:|---:|
| Native selectors, zero skips | 404/404 | 404/404 |
| Supplemental DTN cases | 19/19 | 19/19 |
| Separate A47 strict comparisons | 3 failures | 3 failures |
| A47 mismatch controls | 3/3 | 3/3 |
| Separate finite V18 strict comparisons | 2 failures | 2 failures |
| V18 independent-chain controls | 2/2 | 2/2 |

The native counts use the final successful run of each path and mode.
Three compilations overlapped an edit to the shared satellite test
helper and failed. Fresh builds passed. The two-node TLS and wire-peer
suites each passed eight cases. The wire peer used the documented
`uv run --with cryptography` environment after the default interpreter
lacked that module. The contact-refusal suite passed three cases.

The separate [boundary checks](check-boundary) distinguish a failed
expectation from a broken setup. In both builds the three A47 checks
failed on the missing agreement marker and produced the mismatch
marker in the paired controls. The coded and uncoded V18 comparisons
again failed to observe an announced finite reservation transition.
Both controls observed independent chains after quiet time. The
[earlier analysis](remaining15.md) explains the scope of that expectation.
