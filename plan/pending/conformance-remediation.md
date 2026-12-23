# Strengthen the black-box conformance tests

Start with the six high-severity gaps. A test is ready when the intended stimulus reaches the relevant endpoint, a plausible wrong response fails, and the positive control succeeds. Keep failures visible when the tested profile lacks a behavior.

Use the [audit](../../audit/conformance-6882c219/README.md) as the baseline. Its [41 findings](../../audit/conformance-6882c219/findings.csv) specify the counterexamples. Its [176 requirements](../../audit/conformance-6882c219/requirements.csv) link each clause to the [assertion groups](../../audit/conformance-6882c219/groups.csv) and identify the remaining cases by mode. Preserve that snapshot. Record new results separately.

## Current results

The [current verification](../../audit/conformance-current/README.md)
records the Class A correction, replay results and scope decisions.
The [priority table](../../audit/conformance-current/priorities.csv)
accounts for all 151 previously partial requirements. Start with the
12 P1 rows. Each specifies a discriminating check and links to the
fixture numbers in the [execution index](../../audit/conformance-current/tests.csv).

## Before the Class A correction

The [13-finding follow-up](../../audit/conformance-recheck-follow-up/README.md)
found incompatible nominal starts on the two AIS channels in Class A
entry runs 3 and 9. Both builds reproduced the failure before the
correction. The tests require the Table 16 relationship between channels.

## Previous recheck

The [recheck](../../audit/conformance-recheck/README.md) records the two
independent reviews, debug and release execution and remaining gaps.
A18 now enforces the announced slot chain in ten cases per build.
The [requirements table](../../audit/conformance-recheck/requirements.csv)
separates that evidence from selection of the nominal start.

## Earlier results

The [full audit](../../audit/conformance-full/README.md) covers 377 native
fixtures. Its [progress table](../../audit/conformance-full/progress.md)
confirms two reviews and two successful build selections for every path.
The [new findings](../../audit/conformance-full/findings.csv) identify
18 issues, including eight high-severity concerns. The original 176
requirements and the newly identified ASM priority rule V66 have
[per-mode evidence](../../audit/conformance-full/requirements.csv).
The [follow-up](../../audit/conformance-full-follow-up/README.md)
records the result for each of the 18 findings. The strict A18 first-frame
comparison failed in both builds at that revision. V66 now checks the transmitted order
and completion identifiers in both builds. Licensed NMEA definitions
remain unavailable. The records below retain historical counts and
finding IDs for each stage.

The latest changes restore release comparisons for A52, V09, V10 and
V65. The first three check state or selected slots. V65 enumerates the
slot maps directly. For V33 the competitor must now use its actual grant
and physical band. The [loss fixture](../../tests/protocol/vdes/M20922VdeTerFragmentLoss.test)
requires the expected retransmitted ordinals, including three unsuccessful
retries of fragment zero.

The [incremental audit](../../audit/conformance-b275f0be/README.md) reconciles
the 41 original findings. **37 have passing checks in the selected profiles**
including all six high-severity findings. Four are explicit exclusions.
F40 retains its earlier scope. F16 excludes [JANUS coding, interleaving and hopping](../../doc/project/evidence/model/janus/coverage.md#physical-layer-exclusion-f16).
F19 and F20 exclude [ASM bit processing and spread-waveform detection](../../doc/project/evidence/model/vdes/coverage.md#physical-layer-exclusions-f19-and-f20).
All three waveform gaps remain untested. No coverage credit is assigned for exclusions.

The [371-fixture follow-up](../../audit/conformance-follow-up/README.md)
predates these changes. Counts below describe each stage at the time it ran.
The current results include four new AIS fixtures and the three former
TCPCL failures in the regular selection.

### Release checks for the other 74 requirements

All 135 partial requirements now have release checks for the comparisons
listed in the [review](conformance-partial-review.md). Among the 74
recommendations, options and selected profiles, 34 were already active.
The remaining 17 mixed and 23 debug-only rows cover 33 AIS and seven ASM
requirements. The tests now use [AIS_CHECK](../../tests/protocol/ais/AisCheck.h)
and [ASM_CHECK](../../tests/protocol/vdes/AsmCheck.h) for those comparisons.
A failed condition throws in either build. Internal debug assertions can
remain where release evidence does not depend on them.

The 54 selected native fixtures passed in each mode, including all users
of the four changed ASM helpers. Two temporary release controls changed
the expected AIS transmission count and the spacing of periodic ASM
bursts. Both failed at the intended comparisons.

The earlier follow-up had 371 native fixtures. Relative to the 364-file
audit, nine were added and two duplicate terrestrial mode fixtures were
removed under F41. Independent cross-review of the nine additions
identified two missing comparisons. The continuation test now checks the
message types at the frame boundary. The forwarding test now observes the
ACK before the local report. This follow-up does not replace the baseline
group-by-group assessment of effectiveness.

### Canonical blocks and extensions

[BundleEncoding_1](../../tests/unit/BundleEncoding_1.test#L499) passed 35
additional decoder inputs in debug and release. Each block has a fresh
CRC-32C. These checks cover B07–B10.

| Rule | Inputs | Observation |
|---|---:|---|
| [RFC 9171 §4.2.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.4) | 18 | Six controls leave the report bit clear. Twelve requests set bit 1 on the payload or Bundle Age, with or without unassigned bit 7. Anonymous and administrative requests returned `MALFORMED`. A named request returned `UNSUPPORTED`, a profile limit. |
| [Previous Node](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.1) | 2 | A literal relay node and block number survived decoding. A second occurrence with a different block number failed. |
| [Bundle Age](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.2) | 5 | A nonzero creation timestamp allowed an age of 24 ms. Advancing by 1 ms gave the independently constructed 25 ms block. Duplicate, negative, Boolean and array ages failed. |
| [Hop Count](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3) | 10 | Limits 1 and 255 and a count equal to the limit decoded correctly. Limits 0 and 256, a duplicate, two wrong field counts and two invalid field types failed. |

Four release controls cleared a prohibited request on each restricted
bundle type, left the expected age unchanged and changed the expected
maximum hop limit to 254. Each failed at the intended comparison.

### BPv7 status assertions and timestamps

A request for reception and delivery produced two separate reports.
The decoder still cannot read both assertions in one report.
[RFC 9171 §6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-6.1.1)
defines at least four status items in order of reception, forwarding,
delivery and deletion. The original bundle's status time flag determines
whether each true item carries a timestamp. False items carry none.

[BundleDeliveryReport](../../tests/protocol/dtn/BundleDeliveryReport.test#L165)
passed cases 0–21 in debug and release. Cases 20 and 21 request both events
for the same bundle. The fixture checks the exact bytes submitted at 5.0
and 5.1 seconds and the two indications at the requester. Case 20 carries
event times of 3001 and 4250 ms. Case 21 omits both times. The 100 ms
spacing fits the one-second return contact and applies only to these
cases. Separate reports and their order describe the tested profile.

[BundleEncoding_1](../../tests/unit/BundleEncoding_1.test#L574) passed
39 additional checks in both builds using independently constructed
status items and fresh checksums.

| Wire input | Count | Observed result |
|---|---:|---|
| Each single assertion with and without time, plus explicit time zero | 9 | Accepted with the expected timestamp presence and value |
| All 11 multiple-assertion combinations with and without times, plus two fragment reports | 24 | `UNSUPPORTED` without exposing a partial report |
| Short array, empty item, integer flag, time on a false item, negative time or extra item field | 6 | `MALFORMED` |

A separate release probe added a fifth false item to a reception report
(`8581f581f481f481f481f4`). Both whole and fragment reports returned
`MALFORMED`. The RFC gives a minimum of four, so the suite leaves this
extension limit open. It does not require rejection.

Eight temporary release controls failed as expected. They reduced two
assertions to one, shifted a timestamp, omitted explicit zero, replaced
an invalid item with a valid one, disabled the time flag, dropped the
delivery request, shifted the second submission by 1 ms or restored
one-second pacing for the paired request.

```sh
for mode in debug release; do
    MODE=$mode .agents/skills/ardora-simulation/scripts/with-ardora tests/run-test \
        tests/unit/BundleEncoding_1.test tests/protocol/dtn/BundleDeliveryReport.test
done
```

### BPv7 primary blocks and relay edits

[BundleEncoding_1](../../tests/unit/BundleEncoding_1.test#L453) passed
18 additional decoder inputs in debug and release. Three controls passed
with fragment reception enabled. The whole bundle has nine fields. Two
eleven-field fragments carry one byte at offsets 2 and 4 of a five-byte
application data unit. Moving that byte to offset 5 exceeded the declared
length and returned `MALFORMED`.

All 15 negative inputs returned `MALFORMED`. They vary version, field
order, integer types, fragment flags, extent fields and bounds. Each
CBOR array contains its declared number of items and a fresh CRC-32C.
The negative inputs therefore distinguish BPv7 rules from truncation
and checksum errors. The eight- and ten-field forms with a targeting
integrity block remain outside this test.

All 27 [BundleFormat](../../tests/protocol/dtn/bundle-format.md#unsupported-extension-at-a-relay)
runs passed in each build. New cases 25 and 26 check B02, B03 and B07
together. The relay replaced discarded block 2 with Previous Node,
preserved the primary block and private blocks 5 and 3 byte for byte,
and delivered once. An unassigned flag on both a retained and a discarded
block left the processing decisions unchanged.

Eight temporary release controls failed at the intended comparisons.
Five made invalid inputs valid by restoring version 7, correcting field
order, switching the fragment flag in either direction or correcting the
last offset. Three changed the expected relay output by replacing the
primary, changing the Previous Node number or stripping the unassigned
flag. The baseline finding count and fixture count are unchanged.

```bash
for mode in debug release; do
    MODE=$mode .agents/skills/ardora-simulation/scripts/with-ardora tests/run-test \
        tests/unit/BundleEncoding_1.test tests/protocol/dtn/BundleFormat.test || exit 1
done
```

### Uplink recovery after 200 allocated bursts

All five [V51 cases](../../tests/protocol/vdes/vde-sat-sessions.md#counting-the-200-allocated-bursts)
passed in debug and release. The ship retried all 176 outstanding fragments
in positions 201–376 when the grant provided 390 positions. It left the
last 14 unused. Each retry matched its original fragment byte for byte,
including the shorter last fragment. With 360 positions the ship retried
160 fragments. With 180 it retried none.

The three new cases replace the first satellite acknowledgment with a
scripted renewal and suppress further replies at the ship. They establish
how the ship uses the additional slots. The two existing cases retain
the satellite's seven-subframe renewal and ten retries. The satellite
delivered the payload once in each case. The ship reported success only
when it received the final acknowledgment. All four timeout cases matched
the final reply deadline.

Seven related fixtures passed in both builds. Five temporary release
controls failed after shortening the scripted grant, moving the first
retry one slot early in the expectation, limiting the expected retries
to 175, shifting the final retry's payload comparison by one byte or
offsetting the expected timeout by one tick. The baseline finding count
and the 370-file inventory are unchanged.

```bash
for mode in debug release; do
    MODE=$mode .agents/skills/ardora-simulation/scripts/with-ardora tests/run-test \
        tests/protocol/vdes/M20922VdeSat{UplinkAckRollover,UplinkAckHistory,UplinkSession,Allocation,Broadcast,Retry,DownlinkSession,FinalAckTimeout}.test || exit 1
done
```

### Concurrent uplink retries

All five [V50 cases](../../tests/protocol/vdes/vde-sat-sessions.md#two-concurrent-uplink-sessions)
passed in debug and release. Across 22 message 13 replies per build,
the test checked every bit of each 200-bit mask against the ship's
allocation, including idle bursts. The two histories shifted by 30 and
90 positions per subframe respectively.

With three losses on channel 7, a limit of two retries produced
`VDE_NO_ACK` and no delivery. The last reply reported the loss and
renewed zero subframes. Raising the limit to three allowed the same
fragment to arrive on the next attempt. Channel 6 completed after one
retry in both cases. Every retry matched the original 73 bytes.
The fixture uses Link ID 21 throughout. Mask reset after a link change
remains untested.

Four neighboring fixtures passed in both builds. Five temporary release
controls failed when the comparison used the other ship's session,
counted transmitted fragments instead of allocated positions, shifted
the retry bit, compared different payload offsets or changed the retry
limit. The inventory now contains 370 fixtures. The 41 baseline findings
are unchanged. The V51 review entry now gives the fixture's actual
325 s observation time.

```bash
for mode in debug release; do
    MODE=$mode .agents/skills/ardora-simulation/scripts/with-ardora tests/run-test \
        tests/protocol/vdes/M20922VdeSat{UplinkAckHistory,UplinkAckRollover,UplinkSession,Retry,DownlinkAckHistory}.test || exit 1
done
```

### Satellite downlink acknowledgment history

All seven [V48 cases](../../tests/protocol/vdes/vde-sat-sessions.md#recovering-a-lost-fragment-from-acknowledgment-history)
passed in debug and release. Losing zero, one or two replies after
burst 2 moved the same loss through masks 2, 1 and 0 of message 29.
The satellite retried fragment 1 in bursts 3, 4 and 5 respectively.
When bursts 2 and 4 were lost together with replies 2 and 3, the next
reply prompted retries of fragments 1 and 3. Each successful case
delivered the original 3,000 bytes once.

With the original and two retries lost, N=2 produced `VDE_NO_ACK`
without delivery. N=3 allowed the next retry to complete delivery.
The N=2 run included a final grant with no data transmission. The ship
marked the empty burst missing. That observation does not identify a
further request for the same fragment. Receiver request limits and
simultaneous data channels remain open.

All three pairwise swaps of the observed mask octets failed in temporary
release controls with a full history. Changing N or expecting a different
retry fragment also failed. The four neighboring fixtures passed in
both builds. The inventory now contains 369 fixtures. The baseline
finding count is unchanged.

```bash
for mode in debug release; do
    MODE=$mode .agents/skills/ardora-simulation/scripts/with-ardora tests/run-test \
        tests/protocol/vdes/M20922VdeSat{DownlinkAckHistory,DownlinkAckLimit,DownlinkSession,Retry,FinalAckTimeout}.test || exit 1
done
```

### Satellite downlink acknowledgment limit

All five [V49 cases](../../tests/protocol/vdes/vde-sat-sessions.md#consecutive-missed-downlink-acknowledgments)
passed in debug and release. Losing the first two acknowledgments stopped
the six-fragment transfer at 114.668578351427 s with N=2. The same losses
allowed complete delivery with N=3. Losing a third consecutive ACK at
N=3 stopped transmission at 136.268578351427 s. Two pairs of losses
separated by one received ACK still allowed delivery.

The probe checked the session, grants, fragment indices, acknowledgment
masks and completion time. No further grant or fragment appeared through
235 s in the two stopped sessions. Grants cover one subframe each.
A longer-lived grant and distinct missing fragments in the three masks
remain separate tests.

The downlink session, final ACK timeout, zero retry and uplink rollover
fixtures also passed in both builds. Four temporary release controls
failed when the limit changed, the losses became consecutive, an index
was repeated in the expectation or the deadline moved by one tick.
The inventory now contains 368 fixtures. The 41 baseline findings are
unchanged.

```bash
for mode in debug release; do
    MODE=$mode .agents/skills/ardora-simulation/scripts/with-ardora tests/run-test \
        tests/protocol/vdes/M20922VdeSat{DownlinkAckLimit,DownlinkSession,FinalAckTimeout,Retry,UplinkAckRollover}.test || exit 1
done
```

### BPv7 block numbers and report requests

[BundleEncoding_1](../../tests/unit/BundleEncoding_1.test#L377) passed
in debug and release with 32 additional decoder inputs in one fixture.
Each changed block carries a fresh CRC-32C computed by the test. The
decoder receives literal CBOR fields and the existing independent
forwarding report payload.

| Requirement | Controls and observations |
|---|---|
| B02, RFC 9171 §4.1 | Extension numbers 2 and 3 leave 4 available. Numbers 5 and 3 leave 2 available. Both sequences passed. The decoder rejected an extension numbered 0 or 1, two distinct extension types numbered 3, and a payload numbered 0 or 5. Number 5 was unused, isolating the payload numbering rule. |
| B06, §4.2.3 | A named source could permit fragmentation. An anonymous source permitting it returned MALFORMED. A nonfragmentable administrative record passed. Clearing its no-fragment flag returned UNSUPPORTED, a profile limit. |
| B06, report requests | Reception, forwarding, delivery and deletion requests each passed for an ordinary named source. Each returned MALFORMED for anonymous and administrative bundles, both with a null report-to endpoint and with a named recipient. |

The nonfragmentable anonymous bundle without requests returned numeric
status 4. The comparison excludes MALFORMED and BAD_CRC. It does not
establish anonymous acceptance or identify the cause of the disposition.

Four temporary release controls failed at the intended comparisons.
They restored distinct extension numbers, restored payload number 1,
set the anonymous no-fragment flag and removed the administrative
deletion request, respectively. These checks cover decoder behavior.
The baseline finding count remains unchanged.

### TCPCL contact, refusal and satellite recovery

[BundleTcpSession](../../tests/protocol/dtn/BundleTcpSession.test) now runs
all 33 cases in both modes. The [separate runner](../../tests/protocol/dtn/check-tcpcl-contact-refusal)
also passed all three previously failing cases in each build.

| Case | Original observation | Corrected behavior under RFC 9174 |
|---|---|---|
| T01, 27 and 29 | RST when either endpoint waited in vain for a contact header | After the configured 20 s wait an established socket closes with FIN in either role (§4.1). |
| T10, 28 | A single refusal for START and END queued together | The receiver repeats XFER_REFUSE for the crossing END, counts one rejected transfer and accepts zero segments (§§5.2.4–5). |

Case 30 offered version 5 and observed the version 4 contact followed
by Version Mismatch. Case 31 checked the termination reply bit and
reason 3. In cases 0 and 10 the socket probe compared each ACK against
the segment ID, flags and cumulative length. It checked one complete
59-byte segment and two distinct transfers without interleaving. The
stream framer supplies the message boundaries. Reducing the first
case's segment limit to 19 bytes failed the single-segment control.

In case 23 the passive endpoint remained silent for
100 ms and then negotiated successfully. Case 24 set a reserved flag
and still delivered the bundle. Case 26 changed one magic byte and
received FIN without TCPCL data. The 100 ms allowance for that close
is a fixture bound.

In case 25 the active endpoint submitted its header at TCP establishment.
With 19 bytes allowed per segment, case 1 takes four segments to deliver
the 59-byte bundle. The scripted receiver in case 25 refused transfer 0
after the first segment. The socket trace saw the complete refusal before
termination, and the sender reported one segment, one rejection and zero
acknowledged transfers. Case 32 restricts the TCP receive window to 32 bytes. The peer sends
its refusal as soon as the transfer ID is readable, then requires the
remaining segment bytes after the sender has received the refusal.
Opening the window to 65,535 bytes removed the prefix condition and
failed the probe. This tests a split TCP stream. It cannot establish
the behavior of an application API that accepts only a partial write.
Endpoint probes check exact payloads and delivery counts at finish.

Both [satellite runs](../../tests/protocol/vdes/vde-sat-sessions.md#counting-the-200-allocated-bursts)
delivered once. The same ten retries occupied the last ten positions of
the grant. Losing the final ACK changed success to `VDE_NO_ACK` without
further uplink transmissions through 325 s.

Three temporary release controls failed as expected. Valid magic elicited
data in the rejection case. Refusing transfer 1 instead of 0 elicited
MSG_REJECT. Leaving the vessel receiver on produced success in the loss
case. In the initial black-box pass no
implementation source was inspected. The subsequent TCPCL fixes changed the implementation.

Run from the project root.

```bash
run=.agents/skills/ardora-simulation/scripts/with-ardora
for mode in debug release; do
    MODE=$mode "$run" tests/run-test tests/protocol/dtn/BundleTcpSession.test \
        tests/protocol/vdes/M20922VdeSatUplinkAckRollover.test || exit 1
    MODE=$mode "$run" tests/protocol/dtn/check-tcpcl-contact-refusal
done
```

### Reassessment of 135 partial requirements

The [requirement review](conformance-partial-review.md) links all 135
baseline debug partials to their current checks and remaining tests.
All 61 mandatory rows and the [other 74 rows](#release-checks-for-the-other-74-requirements)
retain their cited comparisons in release. Missing scenarios remain open.

All 88 mapped mandatory fixtures passed in each mode after correcting
[BundleAgent_1](../../tests/module/BundleAgent_1.test). The first run
failed because a new counter separated two expected scalar lines.
The revised checks enforce the named values independently and validate
delivery identity and bytes in release. Four negative controls failed as
expected. The baseline finding count is unchanged.

### Release checks for BPv7 and VDES

The final 14 mixed mandatory rows now have release checks. The change
also reaches V06, V08 and V24 through shared fixtures. The 41 original
findings are counted separately.

| Requirements | Release evidence and limits |
|---|---|
| B01–B07, B09, B22 | [Bundle encoding](../../tests/unit/BundleEncoding_1.test) compares bytes, fields, size boundaries, every truncated prefix, flag handling and decoder statuses. A valid indefinite block array remains outside this codec profile. |
| B07, B18, B22 | [Bundle format](../../tests/protocol/dtn/BundleFormat.test) runs 0–24 check registration, relay input where a single wire image is expected, delivery identity and payload. The six-byte case checks every byte. |
| V07 | [Candidate rules](../../tests/protocol/vdes/M20922VdesAisAsmCandidateRules.test) runs 0–6 must reach the tier comparison. [Shore access](../../tests/protocol/vdes/M20922AsmShoreRandomAccess.test) runs 0–1 check the selected slot. [Late conflict](../../tests/protocol/vdes/M20922VdesLateAisCommitment.test) runs 0–3 check suppression and recovery. |
| V25, V27 | [Terrestrial physical layer](../../tests/protocol/vdes/VdeTerPhyTestSupport.h) checks bytes and timing for Link IDs 11 and 17, both bulletin bands, the exact set of clean receptions and the reason for rejecting an oversized bulletin. |
| V56 | [ASM framing](../../tests/protocol/vdes/M20922AsmFrameEncoding.test) and [MITDMA encoding](../../tests/protocol/vdes/M20922AsmMitdmaEncoding.test) check field values and complete encoded vectors. In M.2092-2 Table 31, missing blocks 0, 2 and 14 give mask `0x4005`. An all-zero mask alone cannot detect reversed bit order. |

**Two BPv7 inputs had competing reasons for rejection.** A definite
two-item array still had a trailing break. Removing it isolates the
array form. The nonpreferred encoding of version 7 retained the old
primary CRC. Recomputing it gives `0x359b5deb`. A temporary change to
that value still yielded the expected malformed status. The fixture
now validates the reference CRC before calling the decoder. Rejection
of the definite array describes the selected profile. RFC 9171 §4.1
also permits normalization before processing.

**Verification.** All 18 affected fixtures passed in debug and release.
The selection comprises two BPv7 fixtures, two ASM vector fixtures and
14 consumers of the changed VDES test helpers. All 18 final temporary
release controls failed as intended. They varied decoder expectations,
reference CRC, endpoint identity, delivery data, candidate completion and
tier, terrestrial bytes, duration and exception reason, acknowledgment
mask and reservation increment. No implementation files were examined
or changed in this pass.

### Release checks for AIS and ASM

The seven previously debug-only mandatory rows now have release checks.
The [detailed review](conformance-partial-review.md) records remaining
scenarios. This work changed tests and the fixture inventory only.

| IDs | What can now fail in release |
|---|---|
| A02 | Missing clock reports, wrong synchronization state or source phase, or an empty observation interval after qualification or loss. |
| A05 | Wrong UTC seconds, off-grid reports, inconsistent evaluated frame numbers, incorrect advertised slot numbers or use of a reservation spanning the minute boundary. |
| A06 | Missing, additional, late or overlong Message 8 transmissions in the selected FATDMA, ITDMA and multi-slot RATDMA cases. |
| A07 | Reuse by the protected near station, no reuse by the distant station, or selection of a slot still reserved by another owner. |
| A49 | Wrong report count, first transmission outside 60–720 s, a daily interval outside the fixture's access allowance, or wrong manufacturer identity. Counts are checked before indexing. |
| V15 | Wrong load or transmission count, or a second start outside the first slot after the expected quiet time. All five variants are explicitly selected. |
| V22 | Wrong encapsulation length, delivery or success counts, AIS application identifiers, payload length or either payload byte. |

The [radio observer](../../tests/protocol/ais/AisBurstCheck.h) compares
actual transmitter starts and ends with the sender's reports. These
fixtures use a zero-phase grid of 2,250 slots per minute. Starts may
differ from the rounded grid by one simulation tick. Ends must stay
within the span. FATDMA uses fixture sizes, ITDMA isolates the two-slot
application burst by function ID and RATDMA derives the span from encoded
length. This leaves an independent stuffing calculation open. The
[ASM socket case](../../tests/protocol/vdes/M20922AsmBroadcastDelivery.test)
does not establish the behavior of a repeater receiving AIS over radio.

All 12 selected AIS fixtures and all six fixtures using the ASM access
helper passed in debug and release. Nine temporary release controls
failed at the intended comparisons. They changed the expected source
state, rollover slot, distant station outcome, configured manufacturer,
10% load multiplier and expected payload byte. Three more controls
added one slot to the measured end in each access mode's comparison.

### Implementation changes after the black-box review

**F03.** [Bundle format cases 21–24](../../tests/protocol/dtn/bundle-format.md)
now pass in the default selection. The relay preserves the private block,
removes only that block, or deletes the whole bundle according to the flags.
Deletion wins when both flags are set. Case 0 now uses an explicit delete
flag for its negative control because a flags-clear unknown block can pass.
[Report case 12](../../tests/protocol/dtn/bundle-hop-limit-report.md) checks
the actual return bytes and reason 11 at the source. The codec also
distinguishes reason 11 from unassigned code 17. This covers ordinary whole
data bundles and requested deletion reports. Block-specific reception reports,
protected bundles and fragments remain outside the new behavior.

**F06.** [Bulletin reception cases 6–12](../../tests/protocol/vdes/vde-ter-bulletin-board.md)
now pass in the default selection. The ship verifies a signed update against
a pinned certificate before caching it. Damaging the signature under the
same certificate leaves version 1 active and produces the same single mobile
burst as no update. The valid update selects version 2 and suppresses the
burst. Unsigned boards require an unpinned receiver and zero authentication
fields. The signed byte layout is a simulation assumption. These tests do
not establish interoperability with shore equipment.

**Verification.** All 28 fixtures passed in each of debug and release with
INET `fc85ff93b4`. These comprise 20 DTN protocol fixtures, four Bundle unit
fixtures and four VDE terrestrial fixtures. The three protocol fixtures
directly exercising F03 and F06 ran 25 format, 13 report and 13 reception
cases per mode. Release results cover explicit comparisons and output checks.
The [focused runner](../../tests/protocol/check-conformance-gaps) passes
both complete default fixtures and the three F25 cases.

### AIS entry and reservation results

Seven fixtures passed in debug and release, with 36 runs in each mode.
This pass changed tests and documentation only. The first five rows below
cover six findings, including the documented run selection.

| Finding | Fixture and runs per mode | What the comparison establishes |
|---|---|---|
| F07 | [Entry](../../tests/protocol/ais/M13716AisClassAEntry.test) and [restart](../../tests/protocol/ais/M13716AisStationRestart.test), one each | Every ship RF start is observed. The first frame decodes as Message 3 after at least a minute of listening, including after restart. The shore receives the initial entry on the same channel. |
| F12, F13 | [Shore advertisements](../../tests/protocol/ais/M13716AisShoreReservations.test), one, and [scripted reservations](../../tests/protocol/ais/M13716AisPendingShoreReservation.test), eight | Both channels carry the expected blocks. The scripted pair has distinct fields. A matching nearby base excludes slots 2254–2258. An absent or mismatched base leaves them eligible. A separate repeating reservation blocks entry until timeout. |
| F21 | [Addressed command](../../tests/protocol/ais/M13716AisAddressedShoreChannel.test), one | The known target was last heard on A. The first command uses A despite configured B. The unheard target uses B. Both destinations are checked. |
| F39 | [RF occupancy](../../tests/module/AisRfOccupancy_1.test), one | Each receiver and transmission pair occurs exactly once. Per-channel occupancy matches the independently integrated union of arrival intervals. |
| F40 | [ITDMA](../../tests/protocol/ais/M13716AisBinary8Itdma.test), 23 | Run 22 combines Class B SO with a Class A-only Message 1 and Message 3 size test. Class B SO uses Message 18. The selector retains run 10 and checks the total executed count. Many ITDMA assertions remain debug-only. |

Five temporary debug changes triggered the expected failures. A 90-second
silence requirement rejected the first transmission. A wrong block timeout,
a matching base substituted for the mismatched one and a forced channel B
expectation failed their respective checks. Duplicating one arrival in
place of another failed the pair comparison with the count unchanged.

**A17 now controls the nominal start.** [Six entry runs](../../tests/protocol/ais/M13716AisEntrySelection.test)
force starting slots 2250, 2400 and 2625 after the listening minute.
For a nominal interval of 375 slots the fixture computes both whole-slot
edges within ±37.5 and excludes slots before 2251. It checks every free
candidate and compares the first Message 3 radio start with the selected
edge. This opt-in profile leaves the distribution and busy channels untested.

### AIS reporting and assignment results

**F25 now passes.** The original black-box review exposed a 29.2 s
gap between reports at 760.64 s and 789.84 s after recovery at 600 s.
The gap repeated twice. The follow-up implementation review found that
announcing static data displaced the renewal of a position reservation.
A queued Message 8 could displace another renewal. With both requests
the previous release build produced a 45.8933 s gap.

The MAC now preserves the position schedule after migration. Static
and application traffic use random access while this schedule is active.
In the original long case the ship transmitted both static parts and
used its advertised replacement at 775.44 s. [Recovery evidence](../../tests/protocol/ais/class-b-so.md)
describes the checks and the scope of the change.

The reporting and assignment group now contains 13 default runs across
six fixtures, including both 930 s recovery cases. All passed in debug
and release. The broader F25 regression selection passed all 15 AIS
fixtures per mode, including those six, the congestion threshold and
Class B SO turn cases, Class A static reporting and slot pairs, four
Message 8 access fixtures and post-assignment cadence. The focused
runner passed all three fixtures in each mode.

| Finding or requirement | Runs | Evidence |
|---|---:|---|
| [F22](../../tests/protocol/ais/autonomous-reservation-migration.md) | 4 | Compared all 29, 11, 4 and 11 prior allocations respectively. Checked each release, expected retention, every new keep target, its next-frame recurrence and the cadence across releases. The expected sets are specific to these tracks and seeds. |
| [F23](../../tests/protocol/ais/M13716AisClassAAssignmentPrecedence.test) | 1 | Decoded the slower 1,125-slot command. Every assigned Class A report used Message 2 with a nonzero timeout. Gaps stayed between 8 and 12 s. |
| [F24](../../tests/protocol/ais/M13716AisClassACourseChange.test) | 3 | Heading, course fallback and assignment each showed an initial response within 150 slots and three complete cycles with two supplemental Message 3 reports per regular interval. Each gap in those cycles was within one second of 3⅓ s. The onset interval is checked separately. Track encoding assertions remain debug-only. |
| [F25](../../tests/protocol/ais/class-b-so.md) | 3 | Checked every stable gap, both static parts, the announced replacement slots and the additional Message 8 request and outcome in run 2. |
| [F26](../../tests/protocol/ais/M13716AisClassBSoReporting.test) | 1 | Checked both consecutive 180 s intervals, alternating channels, the extended ITDMA offset to the third position and the Message 24 pair. |
| [A28](../../tests/protocol/ais/M13716AisClassBSoAssignment.test) | 1 | A Message 16 rate of 20 reports per ten minutes held across the turn and speed change. The assignment flag cleared at expiry and the ship resumed 15 s reporting. This covers one rate assignment and seed. |

Run the focused F03, F06 and F25 checks from the project root with matching libraries.

```bash
MODE=debug .agents/skills/ardora-simulation/scripts/with-ardora tests/protocol/check-conformance-gaps
```

### AIS addressed services and unscheduled access

**F14 and F17 have passing service checks.** The [payload fixture](../../tests/protocol/ais/M13716AisAddressedPayloads.test)
decodes and rebuilds 14 addressed and interrogation vectors plus two controls.
The following tests exercise the radio path in both builds.

| Finding | Evidence | Limit |
|---|---|---|
| F14, A54 | [Twelve addressed runs](../../tests/protocol/ais/M13716AisAddressedService.test) cover 6/7 and 12/13, wrong sequence, source or destination before a matching ACK, automatic same-channel acknowledgment, retries at least four seconds apart, exhaustion and the Class B SO exception. | The three-retry default is fixed. The callback must occur at or after the physical end of the matching ACK. |
| F17, A30 and A38 | [72 poll and control runs](../../tests/protocol/ais/M13716AisInterrogation.test) cover CS and SO, both channels, two destinations, Messages 18 and 24 and offsets 0 and 40. [Two busy-channel runs](../../tests/protocol/ais/M13716AisInterrogationBusyRetry.test) check one CS retry window and silence under continued interference. | This profile sends both static parts. Two poll times and no-command controls isolate the tested response windows. Silence is bounded by the observation window. |

**A34 has new partial evidence.** A dimensions change triggers unscheduled
Message 24B without interrogation. [Sensing runs 2–7](../../tests/protocol/ais/class-b-cs.md)
cover an idle channel, recovery from short interference and exhaustion
of all ten candidates under both receiver models. The observable checks
include the actual start within 25 s for successful cases. The internal
nominal time remains unobserved. Eight regression fixtures passed in each
build mode. The optional decoder probe is separate from those results.

### ASM delivery, retry limits and timing

**F09, F27, F28 and F38 have passing comparisons in both builds.** The
[delivery evidence](../../tests/protocol/vdes/asm-delivery.md) gives the
masks, block sequences and slot accounting. The original audit is unchanged.

| Finding | Fixture runs per mode | Result |
|---|---:|---|
| F09 | 3 | Matched every block identifier, countdown, session, channel and retry flag. After the second loss of block 2, the sender repeated blocks 0 and 2 even though only mask bit 2 remained set. |
| F27 | 2 | For each ASM channel the first individual reply and the reply to its retry matched the data channel, reversed endpoints and session. The scheduled reply used its advertised slot. |
| F28 | 6 | Both 22-slot retries completed, including the late start at slot 4253. A 23-slot retry never started. Across two sessions, 10 + 12 slots fit. For 10 + 13 the second retry started exactly 2,250 slots after the first. |
| F38 | 1 | Increments 20 and 255 survived encoding and decoding. The 19-slot case required the expected exception. Unexpected acceptance now fails outside the catch. |
| V05 | 1 | Both Link ID 1 transmissions at slot 2249 and the following slot zero matched independently calculated times and reached the receiver. This is a scripted timing check. |

**F19 is excluded from the packet profile.** The [ASM PHY fixture](../../tests/protocol/vdes/asm-phy.md)
checks radio packet lengths, Link IDs and airtime. The packet-level profile
does not expose the coded and scrambled bit stream needed for V01.
M.2092-2 A3-3.7 also requires scrambling for uncoded modes.

**F28 follow-up.** The seed-0 retry failed before the fix because the
sender left only seven candidate starts for a later block. The MITDMA
planner now leaves space for eight choices at each subsequent selection,
including the ACK for addressed traffic. This also applies to broadcast
data reservations. Run 5 reproduced the failure and now completes from
slot 4253 with the ACK at 4492. The probe checks each advertised data
start and span against radio observations. A separate 22-slot sweep
passed for seeds 0–19 in both modes.

All 24 selected fixtures passed in debug and release, including 22
M.2092-2 ASM fixtures, the ASM motion provider and the slot clock unit
fixture. Five temporary release mutations failed at the intended
comparisons. They changed a second-retry block ID, forced the ACK channel
to ASM 1, understated the second session's demand, supplied a valid
increment to the rejection check and advanced the last-slot burst by one slot.

### Terrestrial VDE access, delivery and mode coverage

The four findings below concern the tests. The terrestrial VDE implementation
is unchanged. The nine retained fixtures exercise 29 runs per build mode.

| Finding | Runs | What now fails |
|---|---:|---|
| [F08](../../tests/protocol/vdes/vde-ter-rac.md) | 2 | Silence, an early start, the wrong RAC slot, a failed request or missing recipient bytes. The old 12-second limit ended before the deferred burst at 15.52 s. The 18-second run covers the fourth search interval. |
| [F10](../../tests/protocol/vdes/vde-ter-autonomous.md) | 2 | A failed request among six callbacks, reuse of a held data channel, a wrong band or a missing, duplicate or altered short message at either map's receivers. Payloads of 7–12 bytes link request IDs to bursts and deliveries. |
| [F11](../../tests/protocol/vdes/vde-ter-sessions.md) | 19 | Any extra segment at shore or either ship, including one with a different source or length. Six fixtures cover relay, fragmentation, concurrency, both broadcast directions and downlink. |
| [F41](../../tests/protocol/vdes/vde-ter-adaptation.md) | 6 | A missing mode run or an empty data trace. Removed ModeCapacity and ModeSignaling, which repeated ModeTransition run 0. All six variants remain in one fixture. |

All 38 `M20922VdeTer*.test` fixtures present after removing the duplicates
passed in debug and release. Historical results
and the original audit retain the two removed names.

Four temporary release probes independently shortened the RAC run to
12 seconds, changed reuse request 4 to a failure, added a shorter segment
at shore and copied a shore delivery to the sending ship. Each failed at
the intended comparison.

The RAC observations establish when transmission occurred. The reuse
observations cannot establish when a future slot entered the candidate
list.

### Terrestrial bulletin acquisition and continuation

**V29 has direct acquisition checks on both channels.** In two isolated
[bulletin runs](../../tests/protocol/vdes/vde-ter-bulletin-board.md#acquisition-on-either-channel),
the mobile acquired version 10 on channel 1024 and version 11 on 2024.
Both runs checked the four actual bulletin bursts, the transition from
no permission to active service and one successful controlled transmission.
Continuous listening between announcements remains unobserved.

**V33 covers renewal, scripted denial and actual exhaustion.** The first five
[continuation runs](../../tests/protocol/vdes/vde-ter-sessions.md#continuation-after-14-fragments)
compare 3,006 bytes with 3,007 bytes. Lane 1 carried only 11 initial
fragments in the exploratory uplink. Lane 2 carried all 14. With one byte
left, the shore returned Messages 13 and 4 together for uplink and issued
an advance ASC assignment for downlink. The exact-fit controls ended
without renewal. In run 4 the fixture replaced the renewal before radio
transmission with EDN 3. The ship failed the request within that signalling
slot and sent no further data. In run 6 a competitor holds a future grant overlapping the protected
renewal interval. The shore itself returned a standalone EDN 3 with
clear negative acknowledgment masks. The incumbent stopped without
partial delivery and the competitor delivered all 700 bytes.

In [run 5](../../tests/protocol/vdes/M20922VdeTerContinuation.test)
a second vessel requested service before the first acknowledgment.
The shore renewed the incumbent's grant and later assigned the same
channel pair to its competitor. Both payloads arrived intact. The
fixture checks Messages 74, 75 and 76 through fragment 13 and Message
74 on resumption. All seven runs passed in each build. Moving the request
to 20 s removed contention and failed the release control.

All 15 fixtures using the two changed helpers passed in debug and release,
including the seven new runs per mode. Five temporary release probes failed
as expected when changing the bulletin leg, dropping a bulletin fragment,
clearing EDN 3, reversing the expected final continuation flag or removing
the uplink renewal. These additions brought the inventory to 365 fixtures.
V29 and V33 are tracked separately from the 41 baseline findings.

### Satellite VDE timing, retries and reception

**F18, F36 and F37 have passing comparisons. F20 is excluded from the packet profile.** The
three affected fixtures exercise ten runs per mode.

| Finding | Runs | Comparison |
|---|---:|---|
| [F18](../../tests/protocol/vdes/vde-sat-sessions.md#counting-the-200-allocated-bursts) | 1 | Check all 206 original fragments and ten retries against the assigned channel, session and independent slot calculation. Check all 200 bits of each ACK. The 24 idle positions count toward the retry threshold. |
| [F36](../../tests/protocol/vdes/vde-sat-phy.md#overlapping-bulletin-starts) | 4 | Match the decoded satellite ID, bulletin version and reception end time. At equal power and one tick of separation, only the later clear version decodes. At 500 ms separation all three packets decode. |
| [F37](../../tests/protocol/vdes/vde-sat-access.md#when-the-next-downlink-may-start) | 5 | Match the first completion to reply arrival or timeout. Require the second short transmission to wait. Both 23-byte deliveries must have the intended endpoints and distinct contents. |

**F20 and V64.** With 50 ms separation at equal power, the receiver
decoded the first overlapping bulletin start. With a one-tick offset
and the second signal 30 dB weaker, it also decoded the first. These
are packet-level observations from the F36 cases. A5-2.5.2 and A6-5
discuss waveform detection with direct sequence spreading. The fixture
exposes decoded packets and no per-code detection results. The separate
handover test checks association across successive passes.

All 32 fixtures using the two satellite helpers passed in debug and
release. Six temporary release probes failed at the intended comparisons.
They duplicated retry index 34 in place of 35, advanced the first retry
by one slot, changed a mask bit, advanced the second short transmission
to one tick before completion, repeated the first payload and substituted
the interfered version for the clear one in the observed decode list.

### BPv7 fragment rejection, report defaults and TCP connection refusal

**F29 has independent checks for each suspect input.** The
[14 reassembly runs](../../tests/protocol/dtn/bundle-reassembly.md)
retain the combined case and add seven isolated inputs and one intact
control. Each damaged CRC produces `BAD_CRC` at the decoder and one refusal
at the agent. The intact prefix then completes `ABCDE` at 1.100 s.
Offering that prefix intact from the start completes delivery at 1.020 s.
The counters distinguish a length conflict from a refusal. They do not
identify the agent's internal deletion reason.

**B21 has default and enabled controls.** The
[UDP relay](../../tests/protocol/dtn/bundle-report-defaults.md) received
all four report requests and emitted no administrative traffic under
the declared defaults. Enabling generation produced reception, delivery
and deletion reports. The UDP submission produced no forwarding report.
In the TCPCL comparison both transfers were acknowledged and delivered.
Only the enabled sender generated the local forwarding report.
[Four TCPCL cases](../../tests/protocol/dtn/BundleTcpReconnect.test)
now combine default and enabled policies with a listening and a closed
port. The sender checks the incoming ACK flags, transfer ID and full
length before accepting a report. A refused open generated no report
even with reporting enabled. All four passed in each build.

**T13 exercises optional retries.** The [connection fixture](../../tests/protocol/dtn/BundleTcpReconnect.test)
matches each open to its response. The default stops after one refusal.
When enabled, retries follow resets by 1, 2, 4, 8, 16, 32 and 60 seconds.
Separate runs exhaust one retry and complete a transfer after the listener
starts. The exact schedule is local policy under RFC 9174 §4.1.

All 22 DTN fixtures passed in debug and release. The native inventory
contains 367 fixtures. Six temporary release probes failed as expected.
They restored each damaged CRC separately, replaced a conflicting
fragment with an out-of-range extent, enabled reporting in each default
control and opened the port in the refusal run.

### Local regression checks (F30–F35)

All six fixtures passed in debug and release. These checks cover local model
behavior and add no standards claims. The inventory remains at 367 fixtures.

| Finding | What the test now checks |
|---|---|
| [F30](../../tests/module/ExternalSegmentMobility_2.test) | Eight runtime operations must fail for the expected reasons. After a premature move at 0.5 s the vessel still reaches 0.75 m at 0.75 s and 1 m at the boundary. The five startup checks remain active. |
| [F31](../../tests/module/MaritimeHybridEnergy_1.test) | Integrate each of 11 consumers’ power changes and check all three storage losses over 2 s. The source uses 3.56144 J, the gateway 1.85424 J and the vessel 5.70 J. |
| [F32](../../tests/protocol/underwaterrouting/DbrOverReservationMac.test) | FAMA and T-Lohi each require one relay transmission and one sink receipt with origin 42, sequence 0 and payload `water`. The sink can hear the source directly, so the checks establish identity at each point without establishing the last hop. |
| [F33](../../tests/protocol/underwaterrouting/marine-dbr-udp-handoff.md) | Compare both admitted records and the complete UDP delivery bytes. At service opening sequence 0 expires with a 1 s lifetime and sequence 1 survives. Both survive with a 2 s lifetime. |
| [F34](../../tests/unit/AcousticDoppler_1.test) | Require finite radial speed, frequency shift and gain before applying the existing tolerance. |
| [F35](../../tests/unit/OceanCurrentMobility_1.test) | Check all three coordinates at 10 s for finiteness and agreement within 1 mm at both depths. These profiles exercise steady currents. |

For F31 the 100 ms preamble and 10 kb/s bitrate give 150.4 ms per ARP
frame and 176 ms for the data frame. The source transmits the request
and data and receives the reply. The gateway has the opposite roles.
The optical radios stay idle. The vessel has four idle terrestrial radios,
one sleeping terrestrial receiver and two idle satellite radios. Active
optical and satellite traffic remain outside this fixture.

Nine temporary release controls failed as expected. They substituted an
unrelated motion error, reduced acoustic transmit consumption from 10 W
to 9 W, changed one payload byte, forced a T-Lohi-only failure, expected
the expired record at the receiver and injected NaN into radial speed,
gain and one coordinate in each depth profile.

## Applicability and baseline gaps

The [baseline inventory](../../audit/conformance-6882c219/requirements.csv)
has eight unresolved requirements in both modes. Seven appeared in the
completion checklist. V64 was already tracked under F20. These decisions
apply to the tested profiles. They do not change the historical verdicts
or the count of 41 findings.

| ID | Decision and evidence | Remaining check |
|---|---|---|
| A35 | [Eight CS runs](../../tests/protocol/ais/M13716AisCsSafetyAck.test) exercise both channels with zero, one, three or four busy intervals. The receiver replies with Message 13 carrying the original sender and sequence or exhausts access. | Optional Message 12 processing is enabled here. The exact candidate counts are profile evidence. |
| J05 | The [tone fixture](../../tests/protocol/janus/JanusWakeTones.test) observes the three consecutive four-chip bursts on the acoustic medium. | Band A timing and frequency bins only. |
| J06 | With the optional prefix enabled, the reservation preamble follows the last tone by 400 ms. Disabled and ordinary-packet controls emit no tones. | No receiver tone detection or waveform claim. |
| J09 | The private profile sends separate baselines. Its follow-up arrives 3.3 s after the announcement. It does not select appended cargo under §2.1.10. | For appended cargo check uninterrupted hopping from the final chip, separate coding and interleaving under the application rules, and sufficient reservation. |
| P01 | The smooth-Earth method applies. The ten numerical comparisons are active in both modes. See the derivation below. | Keep the numerical tolerance separate from physical prediction accuracy. |
| T03 | [TCPCL session](../../tests/protocol/dtn/BundleTcpSession.test) exchanges contact headers ending in `04 00` in both directions. Neither peer advertises CAN_TLS. RFC 9174 §4.3 negotiation selects cleartext. | The [native TLS controls](../../doc/project/evidence/model/dtn/tcpclv4-qualification.md#native-mutually-authenticated-tls) passed eight cases per build using the standalone launcher. Eight [external peer controls](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) per build also checked TLS before SESS_INIT and Contact Failure bytes 05 00 04 for a peer declining TLS in each role. |
| U01 | The [sentence profile](../../doc/project/evidence/protocol/ais/standards.md#ais-sentence-export) now targets NMEA 0183 version 4.30. | The licensed sentence definitions remain unavailable for independent verification. |
| V64 | M.2092-2 A6-5 recommends overlapping signal detection. The [satellite runs](../../tests/protocol/vdes/vde-sat-phy.md#overlapping-bulletin-starts) exercise overlap, but expose only decoded packets. | F20 excludes separate signal detections under a specified spreading and coding profile. |

J16 remains outside the selected profile. The [interval fixture](../../tests/unit/JanusIntervals_1.test)
tries all 16 version values and permits schedule decoding only for version 4.
It cannot establish version 3 Annex E behavior.

### Numerical and sentence checks

**P01.** The [reference calculation](../../tests/unit/reference/spherical_earth_diffraction_reference.py)
uses [ITU-R P.526-16](https://www.itu.int/rec/R-REC-P.526-16-202511-I/en),
Annex 1 §§3.1.1 and 3.2. Equations 11–18b give the polarization factor,
distance term and two height gains. Negating the relative field level gives
additional loss in dB. Equations 21–25 select the horizon branch, test clearance
and interpolate at the modified radius below the horizon. At exact clearance
the script returns zero directly, matching the zero interpolation factor.

At 162 MHz with relative permittivity 80, conductivity 5 S/m and four-thirds
mean Earth radius, the script reproduced all ten [fixture values](../../tests/unit/SphericalEarthDiffractionPathLoss_1.test)
within 0.0005 dB. At 30 km with two 5 m antennas it gives 43.469544 dB
vertically and 49.490542 dB horizontally. These are calculated test vectors,
not published examples. The 0.1 dB comparison tests numerical agreement.
It gives no field accuracy guarantee.

**U01.** The [encoder test](../../tests/protocol/ais/AisNmeaEncoding.test)
now compares both complete sentences. Bits 359 and 360 straddle the split.
Bit 423 precedes two fill bits. The two independent body checksums are
`1E` and `4A`. This checks the encoder directly. The [receiver observation](../../tests/protocol/ais/AisNmeaObservation.test)
now checks all 25 sentences in each nonempty file and an empty loss
file. It independently armors the supplied payloads and computes each
checksum, including both halves of eleven multipart reports and the
sequence wrap. Changing either the wrap or the fill count failed the
release post-run check. Normative verification of the selected NMEA edition remains pending.

**Execution.** Six native fixtures passed in debug and release, 39 runs
per mode. The diffraction, encoder and interval fixtures each ran once.
JANUS wake ran 0–8, TCPCL session 0–22 and satellite interference 0–3.
Four temporary release controls failed at the expected comparisons after a
0.2 dB reference change, a checksum change, a fill count change and removal
of bit 360. Separately, the AIS decoder probe failed in both modes on all
14 addressed or interrogation inputs. Messages 16 and 18 passed.

### Reconciliation of all 20 uncovered debug requirements

| Baseline IDs | Count | Current evidence |
|---|---:|---|
| A28, A34, B16, B21, T05, T07, T11, V05, V29, V30, V33 | 11 | Selected cases including genuine V33 denial. A34 nominal time remains open. T07 now checks the unknown ACK response. |
| A17, T13 | 2 | Controlled nominal starts and refusal-relative retry delays. |
| A30, A38, A54 | 3 | Addressed and interrogation service in the selected profiles. |
| J03, J04, J07, V01 | 4 | Outside the packet profiles under F16 and F19. |

## Remaining scope

The [requirement ledger](../../audit/conformance-full/requirements.csv)
records limitations for each profile. Reopen F16, F19 and F20 when independent
bit, chip or signal observations are available. Keep the original snapshot
unchanged for comparison.

## Historical test-only results

Before the implementation changes, four findings had passing checks. F03 and F06 remained open. A separate probe ran both unresolved comparisons alongside their controls.

| Finding | Fixture and runs | Observation |
|---|---|---|
| F01 | [Constellation handover](../../tests/protocol/vdes/VdeSatConstellationHandover.test), one run | One ship uses a test socket in place of the two traffic generators. Requests at 64 and 184 seconds have distinct 40-byte payloads. Each satellite delivered exactly its payload in its window and both requests completed successfully. This checks the segment service, excluding the traffic generator itself. |
| F02 | [ACK loss](../../tests/protocol/vdes/M20922VdeTerAckLoss.test), run 5 | The first fragment was lost, two responses lost only their ACK and the third response placed the bit in mask 0 alone. The retry followed that response. Both the recovered and fresh segments arrived intact. |
| F03 | [Bundle format](../../tests/protocol/dtn/BundleFormat.test), runs 21–24 | Four independently CRC-checked private type 192 blocks reached the relay. Runs 21 and 22 expected one forwarding event with the block retained or removed respectively. Both produced zero. Runs 23 and 24 passed suppression and retention checks. These two observations alone cannot distinguish deletion for reason 11 from blanket rejection. No deletion reason or optional report was established. |
| F04 | [TCPCL session](../../tests/protocol/dtn/BundleTcpSession.test), run 18 | An ACK for unissued transfer 99 elicited MSG_REJECT with reason 3 and offending type 2. Subsequent fragment replay and reassembly succeeded. |
| F05 | Same fixture, runs 19–22 | Unknown optional items allowed reassembly in both scopes. The critical session item elicited Contact Failure and the critical transfer item elicited Extension Failure for the requested ID. |
| F06 | [Bulletin reception](../../tests/protocol/vdes/M20922VdeTerTbbReception.test), runs 6–8 | No update left version 1 active and one mobile burst was sent. The ordinary higher-priority update activated version 2 and suppressed the burst. A nonzero fingerprint with a zero authenticator produced the same result as the ordinary update. The test interface does not establish a failed verification verdict or a trusted positive control. Confirm the verification profile before treating this as a violation of M.2092-2 A4-4.15. |

### First-stage verification

With the local runner and INET `fc85ff93b4`, all 61 selected runs per build passed. They comprise 23 bundle format, 23 TCPCL, six ACK loss, eight bulletin and one handover run. The separate debug probe passed four of seven, including controls repeated from the default selection. Eleven additional fixtures using the changed terrestrial helpers passed in debug. Release checks cover only comparisons that survive that build.

Four temporary debug mutations failed at the intended comparisons. Repeating the first payload in pass two failed the payload check. Reading mask 1 in place of mask 0 failed the history check. Expecting rejection reason 2 instead of 3 failed the exact response check. Clearing CRITICAL on the transfer item failed the refusal check. This first stage used only the tests and standards.

## Reproduce the current regression checks

Build each mode with the matching INET libraries, then run from the project root.

```bash
run=.agents/skills/ardora-simulation/scripts/with-ardora
for mode in debug release; do
    "$run" make MODE="$mode" || exit 1
    MODE=$mode "$run" tests/run-test tests/protocol/vdes/{M20922Asm*,AsmMotionProvider}.test tests/unit/VdesSlotClock_1.test || exit 1
    MODE=$mode "$run" tests/run-test tests/module/AisSocketAssociation_1.test \
        tests/protocol/ais/M13716Ais{ClassBCsSensing,ClassBCsReports,ClassBCsThreshold,ClassBCsSynchronization,ClassBCsAssignmentQuiet,PayloadEncoding,AddressedShoreChannel}.test || exit 1
    MODE=$mode "$run" tests/run-test tests/protocol/ais/M13716Ais{AutonomousReservationMigration,ClassAAssignmentPrecedence,ClassACourseChange,ClassBSoCongestion,ClassBSoReporting,ClassBSoAssignment}.test || exit 1
    MODE=$mode "$run" tests/run-test tests/module/AisRfOccupancy_1.test \
        tests/protocol/ais/M13716Ais{ClassAEntry,StationRestart,ShoreReservations,PendingShoreReservation,AddressedShoreChannel,Binary8Itdma}.test || exit 1
    MODE=$mode "$run" tests/run-test tests/protocol/dtn/*.test tests/unit/Bundle*.test \
        tests/protocol/vdes/{M20922VdeTerTbbEncoding,M20922VdeTerTbbReception,M20922VdeTerServiceArea,VdeTerMotionProvider}.test || exit 1
done
```
