# ARDORA black-box test audit

**The first tests to strengthen are satellite handover and terrestrial loss recovery.** Both can pass while the behavior a reader would infer from the test is missing. The most important entirely missing cases concern BPv7 extension handling and TCPCLv4 error responses. These are findings about tests. No ARDORA implementation was inspected.

## Progress

- [x] Freeze the test tree at `6882c219aea66d3184747df44d44f389ad422fb5` plus the local runner and maritime changes.
- [x] Collect 147 candidate requirements independently of fixture names and extend them during review.
- [x] Review all 364 native fixtures and their relevant test helpers. Obtain a second assessment for each fixture.
- [x] Review 39 supplementary cases separately.
- [x] Reconcile the most consequential disagreements against comparisons and standards.
- [x] Map group contributions and requirement coverage for both build modes.
- [x] Validate file completeness, line ranges, links and snapshot identity.

## Results

All **364 native fixtures** and **39 supplementary cases** were reviewed. Of the native fixtures, 174 contain a comparison mapped to an identified standard or selected protocol profile, three have unresolved standards provenance, and 187 have no mapped requirement. Those 187 include useful model, integration and regression tests.

In debug, **57 fixtures contribute at least one effective, nonredundant comparison of a standards or profile claim**. Another 104 contribute direct but partial checks without an effective group, and eight contribute only indirect checks. Five repeat evidence retained elsewhere. The corresponding release counts are 35, 64, eight and five, with the remaining 62 losing all nonredundant comparisons of these claims. These counts describe the strongest available evidence per file for this question only. Individual limitations remain visible for every group.

| Evidence | Debug | Release |
|---|---:|---:|
| Effective assertion groups | 416 | 240 |
| Partial | 178 | 121 |
| Indirect | 15 | 13 |
| Ineffective | 0 | 236 |
| Inconclusive | 1 | 0 |
| **All groups including local checks** | **610** | **610** |

| Requirement coverage | Debug | Release |
|---|---:|---:|
| Covered within the stated scope | 6 | 4 |
| Partially covered | 135 | 78 |
| Covered only indirectly | 6 | 6 |
| Uncovered | 20 | 79 |
| Applicability or evidence unresolved | 8 | 8 |
| Outside the selected profile | 1 | 1 |
| **Selected requirements** | **176** | **176** |

The 176 entries are selected obligations, recommendations and profile questions of different breadth. They do not form an exhaustive specification or a compliance score. For example, a correct Message 3 among the observed position reports is useful evidence, but establishing what went on air first requires observing every message type. For a narrower example, I independently recomputed both JANUS version 4 interval tables and matched all 256 reference values.

## How to inspect a test

1. Find its path in [tests.csv](tests.csv). This gives its selector, harness checks and group verdicts for both modes.
2. Use the group IDs in [groups.csv](groups.csv) for the claim, comparison, source lines, limitations and related evidence. For example, G322.1 checks the change of association. G322.2 uses a reception event as a proxy for delivery.
3. Look up the relevant clause and other supporting groups in [requirements.csv](requirements.csv). Filter the debug column to **Uncovered** for the 20 missing cases. Rows without mapped groups remain visible.
4. Use [findings.csv](findings.csv) for the 41 findings and proposed tests. Six are high severity, 31 medium and four low. Severity reflects the impact of missed behavior. Confidence reflects the evidence for the gap. A conditional profile assumption lowers confidence.
5. See [additional.csv](additional.csv) separately for 29 Python methods, six validation configurations and four Qtenv invocations. Three methods depend on showcase helpers outside the permitted tree. The palette probe selects checks based on figures it finds, so missing scenario-specific figures can lead to a different branch.

## What to fix first

| Priority | What the test actually checks | What would distinguish a failure |
|---|---|---|
| 1 · Satellite handover | [Observer and configuration](../../tests/protocol/vdes/VdeSatConstellationHandover.test#L22) track ship 0 changing associations from 1 to 2. Each satellite has to finish a radio reception. Ship 1 sends the second message at 184 s. Neither reception has to be the intended, decoded message. | Send two distinct payloads from **one ship**. Record its association at both sends and require one correct application delivery on the intended satellite in each pass. Reject stale or duplicate deliveries. Correct the description to match the configured windows of 60–120 s and 180–240 s. |
| 2 · Terrestrial VDE feedback | [Session observer](../../tests/protocol/vdes/VdeTerSessionTestSupport.h#L466) stores the newest and preceding masks. [The adaptation observer](../../tests/protocol/vdes/VdeTerAutonomousTestSupport.h#L393) combines all three with OR. A bit in the wrong history position can escape. | Lose one fragment in frame F, suppress two feedback messages while preserving valid grants and check mask 0 alone at F+2. Verify the retried fragment ID and one intact delivery. See M.2092-2 A4-4.9.3 and A4-4.18. |
| 3 · BPv7 unknown block | [Bundle encoding](../../tests/unit/BundleEncoding_1.test#L301) treats reason 11 as unsupported by this profile. [RFC 9171 Table 1](https://www.rfc-editor.org/rfc/rfc9171.html#table-1) assigns it to “Block unsupported”. Unknown flags and bad CRCs exercise different paths. | Give a relay a well-formed unsupported extension. Vary delete and discard flags independently, including both set. Compare forwarded bytes, deletion reason and conditional reporting under [§5.6 step 4](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.6). |
| 4 · TCPCLv4 error handling | [Old socket replay](../../tests/protocol/dtn/BundleTcpResidenceExpiry.test#L277) forbids a rejection in its scenario. [Stream tests](../../tests/protocol/dtn/Tcpclv4Stream.test#L106) check selected bad lengths. | Send an ACK with a never-issued transfer ID on the active session and require MSG_REJECT with Message Unexpected. Toggle CRITICAL on well-formed unknown items at session and transfer scope. Expect Contact Failure termination or Extension Failure refusal respectively. See RFC 9174 [§4.8](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.8), [§5.1.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.1.2) and [§5.2.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.5). |
| 5 · Terrestrial bulletin verification | [Bulletin reception](../../tests/protocol/vdes/M20922VdeTerTbbReception.test) exercises malformed and incomplete inputs. An otherwise acceptable higher-priority bulletin with a failed verification result is a different stimulus. | If verification is in scope, compare success, failure and no input. Under M.2092-2 A4-4.15, failure must leave the active bulletin and subsequent resource selection equivalent to no input. |

## Other cases worth adding

- **AIS startup and reporting.** [The Class A entry observer](../../tests/protocol/ais/M13716AisClassAEntry.test#L15) filters to Messages 1–3 before checking the first transmission. Earlier traffic such as Message 5 could escape. Monitor every ship RF start for the full initial minute and check that the first actual message is 3. In stable reporting periods, check every consecutive interval. Counting enough good gaps can hide extra reports.
- **AIS addressed service.** Where supported, exercise Message 6/7 and 12/13 pairs, wrong sequence numbers, a lost reply and a valid reply after retry. Check the four-second wait, flag and stop condition for Class A. M.1371-6 A2-5.3.1 exempts Class B SO from the retry recommendation. For Message 20, vary the presence and MMSI of the accompanying Message 4 independently of distance.
- **ASM retransmission.** Check each retransmitted block, including block zero, against the requested mask. Test cumulative usage at 22 and 23 slots within a rolling minute, including retries from different sessions. Match individual acknowledgments to their data channel.
- **VDE random access.** [The seven-candidate branch](../../tests/protocol/vdes/VdeTerShortTestSupport.h#L385) accepts an empty transmission list. Preserve the request and provide a later, eligible interval. Verify that deferral leads to another attempt under controlled conditions.
- **JANUS.** The [interval test](../../tests/unit/JanusIntervals_1.test#L13) checks all 128 reservation and 128 repeat indices for version 4. Version 3 is explicitly excluded. Experimental staged wake exchanges do not test ANEP-87 precursor tones. For waveform claims, add independent coded-bit, interleaving and frequency-hop vectors.
- **Local numerical checks.** [Doppler](../../tests/unit/AcousticDoppler_1.test#L34) and [ocean current](../../tests/unit/OceanCurrentMobility_1.test#L77) use absolute-error upper bounds that can accept NaN. Require finite values before comparing tolerances.

## Scope of the evidence

This is a static review of test code, test helpers and primary standards. No simulations were run. A possible passing violation describes a weakness of a comparison. It does not establish observed simulator behavior. The [runner](../../tests/run-test#L7) defaults to debug. An ASSERT-only comparison is valid evidence for that build. Its absence in release matters when using release results to substantiate the same claim.

Across the 364 files, 201 have comparisons active in both modes, 106 have only debug checks and 57 mix mechanisms. A surviving output marker alone earns no credit. For example, [the invalid MITDMA increment test](../../tests/protocol/vdes/M20922AsmMitdmaEncoding.test#L56) catches the exception it throws on unexpected acceptance. Only the diagnostic ASSERT distinguishes that path. The file inventory records explicit selectors. Fixture 104 selects runs 0–21 and 23, so it leaves run 22 unverified. A configured variant is never counted as an execution.

**Overlap.** Fixtures 284 and 286 are byte-identical and repeat variant 0 of [fixture 287](../../tests/protocol/vdes/M20922VdeTerModeTransition.test#L21). Three further groups repeat the same [satellite codec vectors](../../tests/protocol/vdes/VdeSatPhyTestSupport.h#L86) while adding distinct radio scenarios elsewhere in their files. Retain the representative evidence once. Complementary checks address different conditions of the same rule. Overlapping checks revisit a condition with additional evidence. Contribution is unassigned for disabled comparisons and for local claims without a common basis for comparison.

**Review boundary.** The [input manifest](inputs.sha256) identifies all 793 frozen test-tree inputs. Only `tests/run-test`, `tests/maritime/maritime.py` and `tests/maritime/README.md` differed from the pinned revision in that tree. The inventory matched all 364 tracked paths with no untracked additions. The check of source ranges, reciprocal IDs, peer references and input hashes passed. These checks establish inventory and reference consistency. They cannot establish runtime reachability.

**Sources and independence.** The review uses ITU-R M.1371-6 for AIS, ITU-R M.2092-2 for VDES, RFC 9171 for BPv7, RFC 9174 for TCPCLv4 and ANEP-87 Edition A Version 2 for JANUS version 4. These are review assumptions where a fixture does not state its edition. The applicable NMEA edition and the P.526-16 reference derivation remain unresolved. The review does not certify external paper models or every optional capability. Waveform gaps apply when claiming that level of fidelity.

Independent standards reviewers supplied 147 initial entries before seeing the fixtures. The mapping added 29 entries. Fresh reviewers cross-checked all native fixtures in batches. Two GPT-6.1 Terra assignments did not finish, so fresh GPT-6.2 Sol reviewers completed those checks. The reviews are independent by context, with limited model diversity. The supplementary cases received a separate single review.
