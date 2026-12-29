# ARDORA black-box standards review

**Use debug for behavioral coverage.** The reviewed revision defaulted to release. The working tree now defaults to debug for native tests. The table below still grades the reviewed revision. Reassess the ASSERT-dependent cases in debug before using those counts for a later revision.

**Release requires separate evidence.** A release run can report success for a Message 8 payload test that skips its decoder calls at the length boundaries, a Class A entry test that never checks the first report, and an ASM retransmission test that never compares its negative acknowledgment masks. These are weaknesses in the tests. This review establishes no implementation defect.

[Per-fixture findings](tests.csv) cover the 364 tracked OMNeT++ test files at `6882c219aea66d3184747df44d44f389ad422fb5`. [Additional checks](additional.csv) list 29 Python test methods, six model validation configurations and four GUI probes separately. They test tooling, metrics, model behavior or presentation. The native inventory counts a parameterized file once, including when several runs share a helper.

| Standard family | Direct | Partial | Overlapping | Total |
|---|---:|---:|---:|---:|
| AIS, ITU-R M.1371-6 | 6 | 57 | 0 | 63 |
| VDES, ITU-R M.2092-2 | 30 | 76 | 2 | 108 |
| Bundle Protocol and TCPCL, RFCs 9171 and 9174 | 10 | 10 | 0 | 20 |
| JANUS, ANEP-87 Edition A Version 2 | 7 | 6 | 0 | 13 |
| **Total** | **53** | **149** | **2** | **204** |

The other **158 local** fixtures target model choices, integration, research protocols or application behavior. They can provide valuable regression evidence. **Two unresolved** AIS sentence tests need the applicable NMEA or IEC interface edition before assigning standards credit. A protocol name in a topology or an IP transport carrying test traffic does not establish a test of that protocol.

**Direct** means at least one identified feature has a discriminating comparison that survives the default build. It may cover only one role or one part of a clause. **Partial** means the principal claim depends on disabled checks, indirect observations, selected profile assumptions, or an incomplete comparison. Some partial cases are strong in debug. **Overlapping** means the same executable case is already counted elsewhere. These judgments are conservative. They are neither pass rates nor percentages of the standards covered.

The CSV separates the fixture's stated objective from the review judgment. Line numbers locate comparison sites, check routines and harness directives. A helper line locates a relevant branch, sometimes the setup. The ASSERT column identifies textual exposure in the fixture or a directly included test header. A shared header can contain checks for other branches.

## Findings in priority order

### 1. Release can print success after removing the comparison

At the reviewed revision, [tests/run-test](../../tests/run-test#L6) defaulted to release and passes that mode to the probe build. The local OMNeT++ makefile generator supplied `-DNDEBUG=1` for release. Preprocessing an isolated `ASSERT(probe_condition())` with that command produced `((void)0)`. Debug retained the call and exception. The generated Class A test still contained literal ASSERT calls before preprocessing.

134 fixtures contain ASSERT directly. Including direct test headers brings the total to 166 of 364, including 98 of 204 standards-related files. **This is an exposure count.** Other comparisons, explicit exceptions, output checks or even a failing dereference can still fail the run.

* [Message 8 payload](../../tests/protocol/ais/M13716AisBinary8Payload.test#L13) has a useful independent byte vector. Lines 30–35 put the only decode of lengths 6, 7, 126 and 127 inside ASSERT. Release still prints the expected success text. M.1371-6 A7-3.6 Table 55 gives a 56-bit minimum overhead and 1,008-bit maximum for this byte-aligned test.
* [Class A reporting](../../tests/protocol/ais/M13716AisClassAReporting.test#L15) compares three reports, alternating channels, 180-second spacing and the advertised slot increment. A wrong increment can pass release because [the common observer](../../tests/protocol/ais/AisTestSupport.h#L62) prints success after verification returns.
* [ASM retries](../../tests/protocol/vdes/AsmDeliveryTestSupport.h#L258) can report success with an incorrect retransmission flag or mask. The same issue affects [terrestrial PHY timing](../../tests/protocol/vdes/VdeTerPhyTestSupport.h#L159) for duration and tuning.

Keep ASSERT for debug checks and perform setup and state changes outside ASSERT. For documented release comparisons use unconditional failures, as in [JanusCheck.h](../../tests/protocol/janus/JanusCheck.h#L5). Check collection sizes before dereferencing. For each repaired group, deliberately change one expected value and require both builds to fail before restoring it.

### 2. Several incorrect traces still satisfy the test

| Existing check | Passing counterexample | Discriminating change |
|---|---|---|
| [Class A entry](../../tests/protocol/ais/M13716AisClassAEntry.test#L15), M.1371-6 A2-3.3.5.1–2 | A Message 5 precedes the first Message 3. The [filter](../../tests/protocol/ais/AisTestSupport.h#L48) sees only IDs 1–3. | Watch all vessel emissions from startup. Check silence for the first minute and identify the first burst before filtering by message type. |
| [Class B SO congestion](../../tests/protocol/ais/M13716AisClassBSoCongestion.test#L88), Table 2 note 3 | Enough matching gaps remain after an extra report in a stable interval. | Check every eligible gap, with explicit transition windows. After three frames with 2,925 free slots, insert one with 2,924. Require four fresh qualifying frames before recovery and check actual Message 18 spacing. |
| [Shore reservations](../../tests/protocol/ais/M13716AisShoreReservations.test#L16), A7-3.18 Table 70 | The second reservation has a wrong offset or increment. The array still has two entries and element zero is unchanged. | Compare offset, count, timeout and increment for both entries on each channel. Demonstrate that only the second block prevents a candidate transmission. |
| [Terrestrial random access](../../tests/protocol/vdes/VdeTerShortTestSupport.h#L385), M.2092-2 A4-4.21.1 | With seven candidates, permanently discarding the request satisfies the empty-output alternative. | Keep the request live, then provide eight eligible opportunities without other blockers. Require no early burst and a later attempt for that request. |
| [Satellite acknowledgment rollover](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h#L532) | The count and endpoints of the retry sequence agree while two interior positions are exchanged. | Compare all ten positions with the expected sequence for that scenario and correlate the original data. |
| [TCPCL stream](../../tests/protocol/dtn/Tcpclv4Stream.test#L153) | Correct stream bytes can fail if TCP delivers a different callback partition. | Keep callback counts as evidence that the fragmentation stimulus ran. Assess TCPCL using reconstructed messages and state transitions. |

### 3. Two VDE test names add no independent case

[ModeCapacity](../../tests/protocol/vdes/M20922VdeTerModeCapacity.test) and [ModeSignaling](../../tests/protocol/vdes/M20922VdeTerModeSignaling.test) are byte-identical. [ModeTransition](../../tests/protocol/vdes/M20922VdeTerModeTransition.test#L21) differs only by expanding case 0 to cases 0–5. The [shared checks](../../tests/protocol/vdes/VdeTerAutonomousTestSupport.h#L537) already compare 215 and 683 bytes and mode changes. Preserve that case once. Use the other two for capacity immediately below, at and above each payload limit, and for a correctly framed mode response carrying the wrong association. Guard the empty map before reading its first key at line 539.

## Important missing tests

The first five proposals extend behavior already exercised. Each specifies an input that distinguishes plausible competing outcomes.

1. **VDES oldest feedback mask.** M.2092-2 A4-4.9.3 and A4-4.18 define three frames of acknowledgment history. [Session observations](../../tests/protocol/vdes/VdeTerSessionTestSupport.h#L466) keep masks 2 and 1. [Adaptation](../../tests/protocol/vdes/VdeTerAutonomousTestSupport.h#L393) combines all three with OR, losing their order. Lose a specific fragment in frame F, suppress the first two feedback opportunities while maintaining valid grants, and deliver feedback in F+2. Verify the bit in mask 0 only, the original fragment retried and one complete delivery. In a separate case suppress all three replies and check cessation. Existing [timeout tests](../../tests/protocol/vdes/VdeTerSessionTestSupport.h#L633) provide a useful control.
2. **ASM selective retry identity.** M.2092-2 A3-6.5.2 recommends preserving session and original block IDs and counting only the retried blocks. [The existing case](../../tests/protocol/vdes/AsmDeliveryTestSupport.h#L263) checks masks and the first retry explicitly. For a mask of 5 compare the entire retry chain against original blocks 0 and 2, including content, retransmit flags, session, counters and the next ACK. Repeat with no missing blocks and require no retry.
3. **AIS reservation provenance.** M.1371-6 A2-3.3.4.3.1 associates Message 20 with a Message 4 from the same base. Hold the candidate grid and receiver position fixed. Send no Message 4, a different station's Message 4, then a matching one in separate trials. Prove Message 20 arrived each time. Only the match should protect the target slot. Repeat just inside and outside 120 nautical miles. Beyond range the slot can be free, so allow a different legal choice. [The existing pending case](../../tests/protocol/ais/M13716AisPendingShoreReservation.test#L88) expects the matching base.
4. **BPv7 unknown extension disposition.** Insert a well-formed unfamiliar block with a correct CRC before the payload. Vary only the processing flags and recalculate the CRC. Observe the forwarded wire with the block retained, with just that block removed, or with the bundle deleted for an unsupported block. Exercise reporting enabled and disabled. A bad CRC is a separate control for an unintelligible block. [RFC 9171 §5.6, steps 3–4](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.6) distinguishes these outcomes. [BundleFormat](../../tests/protocol/dtn/BundleFormat.test#L27) already supplies wire-level controls.
5. **TCPCL live-session errors.** On an established session send an ACK for an unknown transfer ID. Require MSG_REJECT with reason 0x03 and the rejected message type. Separately send the same unknown transfer extension with CRITICAL clear and set. Require normal processing or XFER_REFUSE with reason 0x05 respectively. [RFC 9174 §5.1.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.1.2) and [§5.2.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.5) distinguish both pairs. [Residence expiry](../../tests/protocol/dtn/BundleTcpResidenceExpiry.test#L284) treats any outgoing rejection as unexpected in its own scenarios.

### Further coverage depends on the intended profile

* **AIS addressed traffic.** If the station supports Messages 6 and 12, add matching, missing and wrong-sequence acknowledgments 7 and 13. M.1371-6 A2-5.3.1 recommends waiting four seconds before retries, a configurable zero to three retries and a Class B SO exception. Verify the retransmit flag and final indication. Message 8 broadcast traffic cannot establish these rules.
* **JANUS physical coding.** The [baseline](../../tests/protocol/janus/JanusBaselineFormat.test#L21) and [interval](../../tests/unit/JanusIntervals_1.test#L17) tests give strong packet evidence. For waveform interoperability, use ANEP-87 A v2 §§2.1.3–4 and 2.1.6 to compare a known 64-bit input against all 144 coded bits, interleaved order and frequency hops. A packet-level model may intentionally stop before this interface.
* **Multiple satellite systems.** M.2092-2 A6-5 discusses overlapping bulletin signals. [Consecutive passes](../../tests/protocol/vdes/VdeSatConstellationHandover.test#L48) do not exercise overlap. If the receiver represents spreading and simultaneous acquisition, vary the supported signal count and verify which board controls each subsequent transmission.

## Evidence and limits

The review used only test fixtures, their test-side helpers and runner, the local primary standards, and an isolated OMNeT++ build probe. No ARDORA implementation, project coverage report or prior audit was consulted. The review assumes the February 2026 ITU editions indicated by test names, JANUS packet version 4 in ANEP-87 A v2, and the two RFCs above. References use clause and table numbers. Neither configured features nor the full product profile can be established from tests alone.

The tracked path inventory matched the CSV exactly. Generating fixtures separately by suite produced 364 default INI files, preserving four repeated basenames across directories. The JANUS reference generator reproduced the checked-in header byte for byte from the standard PDF. This was a static review with targeted tooling checks. No ARDORA simulations or mutation runs were executed. Run selectors are recorded where present. Effective inherited settings, every iteration and every numerical tolerance were not independently validated. Missing coverage means no discriminating check was identified in the reviewed test tree.
