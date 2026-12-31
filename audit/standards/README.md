# ARDORA standards coverage at 52eea6cc747d

This historical review covers the 364 fixtures at the named revision.
For current verdicts and remaining work, use the
[conformance campaign](../../doc/project/audit/campaign/README.md).

**Resolve the JANUS version and BPv7 encoding expectations first.** Some checks would penalize behavior permitted by the cited standards. The strongest existing tests compare independent wire bytes, exact transmission times or selected slots. The largest missing exchanges are addressed AIS traffic, authenticated VDES bulletin handling, and TCPCL negotiation and error handling.

[Per-test review](tests.csv) covers all 364 tracked OMNeT++ `.test` files under `tests/` at `52eea6cc747d0002574298273bf851459be44718`. Each row identifies the asserted outcome, test or helper lines, a limitation or next check, and a reference area where applicable. A suggested extension applies to that row. Another test may already cover it.

## How to read the counts

One file counts once, including files with many runs. Identical files remain separate. **Direct** means at least one assertion distinguishes a specific standard-related behavior from a plausible wrong result. **Partial** means the test supplies indirect or incomplete evidence, or its reference value remains unresolved. **Algorithm** covers a protocol mechanism without an identified formal standard. **Algorithm partial** uses a proxy for such a mechanism. **Support** covers model physics, integration, policy, configuration and instrumentation. A support test can be highly discriminating.

| Test directory | Direct | Partial | Algorithm | Algorithm partial | Support | Files |
|---|---:|---:|---:|---:|---:|---:|
| module | 1 | 4 | 0 | 0 | 79 | 84 |
| unit | 7 | 2 | 0 | 0 | 30 | 39 |
| protocol/ais | 49 | 11 | 0 | 0 | 1 | 61 |
| protocol/vdes | 87 | 9 | 0 | 0 | 12 | 108 |
| protocol/janus | 4 | 2 | 0 | 0 | 2 | 8 |
| protocol/dtn | 12 | 2 | 0 | 0 | 6 | 20 |
| protocol/maritime | 1 | 2 | 0 | 0 | 16 | 19 |
| protocol/acoustic | 0 | 0 | 5 | 1 | 1 | 7 |
| protocol/acousticfama | 0 | 0 | 2 | 0 | 0 | 2 |
| protocol/underwaterrouting | 0 | 0 | 5 | 3 | 6 | 14 |
| protocol/ranging | 0 | 0 | 0 | 0 | 2 | 2 |
| **Total** | **161** | **32** | **12** | **4** | **155** | **364** |

These counts describe the tests, not the percentage of standards requirements covered. A direct test can also contain a questionable expectation. The CSV's reference area points to the relevant section or its first physical PDF page. It does not certify every assertion in that section. The two NMEA tests directly check sentence formats, with edition-level verification outstanding.

This was a static review of test stimuli, fixtures, observer code, assertions, expected errors and output checks. No ARDORA implementation was read. No simulations, build configurations or mutation runs were evaluated. Some tests inspect internal state or call the same codec as the system being tested. Those checks have less independence than external input/output comparisons. Gaps below mean no discriminating check was found in this selection. They do not establish which features ARDORA implements or which profiles it claims.

## Expectations to resolve before adding cases

### JANUS packet version and interval tables

The [2024 evidence ledger](../../doc/project/evidence/model/janus/coverage.md) reviews all 17 relevant fixtures against the primary packet version 4 profile and version 3 compatibility. Earlier CSV ratings describe the original checks. They do not imply version 4 coverage.

From the project root, run `python3 audit/standards/check_janus_v4.py "../ardora-standards/source/nato/ANEP-87 EDA V2 E.pdf"` to compare the Annex B and C equations with all 256 printed seconds values. All entries agreed. This checks the source tables independently of the simulator.

`JanusIdleAccess.test` runs cases 0–39. Case 27 sets version 4, computes a matching CRC, checks for a clean radio reception, then expects one invalid drop, zero delivery and no busy indication (lines 29–37, 193–203, 336–339, 520–523, 645). This is a useful version-3-only policy test if labeled accordingly. It is the opposite of positive version 4 reception evidence.

NATO ANEP-87 Edition A Version 2, Table I and notes (PDF pp. 16–17), specifies packet version 4 and retains version 3 timing through Annex E. The distinction matters even with identical schedule bits. `JanusBaselineFormat.test` lines 16–39 check version 3 and two 10-second examples. Pair them with version 4 inputs and observe the actual end of deferral or next transmission.

| Encoded field | Version 3, Annex E p. 107 | Version 4, Annexes B and C pp. 36, 39 |
|---|---:|---:|
| Reservation index 84 | 10 s | 100.16 s |
| Repeat index 35 | 10 s | 720 s |

**The interval reference needs reconciliation.** `JanusIntervals_1.test` lines 15–30 compare all 256 entries against toolkit digest `0xea698cb7`. [Independent calculation](check_intervals.py) uses the printed Annex E recurrences and exact rational arithmetic. Rounding first to nanoseconds, then to the 10 ns units used in the test gives `0x4645026e`. Rounding directly to 10 ns gives `0xd9f85b83`. Both use unsigned 64-bit big-endian values, reservation first, then repeat, and CRC-32/ISO-HDLC. The [historical procedure](../../tests/protocol/janus/baseline-format.md) identifies toolkit 3.0.5. The [2017 record](../../doc/project/evidence/standard/nato/anep-87-a-v1/catalog.md#anep87-av1-schedule) reports 10.95620604 s for reservation index 85. Annex E gives 11 s. Compare actual per-index outputs, starting with 85, before attributing the difference to rounding or changing the digest. Run `python3 audit/standards/check_intervals.py` to reproduce the comparison.

### BPv7 accepts more than the tested profile

`BundleEncoding_1.test` lines 26 and 125–126 distinguish an indefinite payload byte string from a six-element indefinite-length block array. The test expects the latter to be unsupported. [RFC 9171 §4.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.1) allows indefinite-length items, while [§4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.2) requires the block data byte string to have definite length. The second fixture satisfies that distinction. Independent CRC-32C over the block with its CRC zeroed, including the break byte, gives the stored `e988179f`. Preserve the invalid byte-string case. Add a positive array case for full BPv7 coverage or label the restriction explicitly.

### VDES reservation scope

`M20922VdesMitdmaTier.test` uses `EquipmentTestSupport.h` lines 146–195 to expect an external reservation to make three slots unavailable on both ASM channels. [M.2092-2](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en) A3-4.3.6 distinguishes allocation on a channel from the listed conditions that make a slot unavailable everywhere. Establish which condition applies to this broadcast. Compare it with an addressed reservation for the receiving station and observe actual channel selection. Until then, the stronger expectation is a policy assumption.

## Important features without convincing coverage

| Priority and reference | Evidence boundary | Discriminating new test |
|---|---|---|
| High · AIS A2-5.3.1 and A7-3.4–5, 10–12 | Message 8 broadcasts and addressed shore commands do not exercise addressed binary or safety transactions. | Send 6→7 and 12→13, check matching sequence and destination, lose an acknowledgement and verify the four-second wait, retransmit flag, retry limit and final indication. Include the Class B SO retry exception and a Message 14 broadcast without acknowledgement. |
| High · AIS A2-3.3.2.3 and A7-3.13 | Periodic reporting and assignment do not demonstrate polling. | Send Message 15 to a target and a bystander. Verify requested message type, response slot and silence of the bystander. |
| High · VDES A4-4.15 | `M20922VdeTerTbbEncoding` checks certificate and authentication bytes. `M20922VdeSatSbbEncoding` checks preserved signature bytes. Neither demonstrates a trust decision. | Deliver a verified terrestrial bulletin, then an otherwise acceptable one with failed verification. Compare activation, resource use and expiry with a run in which the second bulletin never arrived. |
| High · JANUS Table I, Annexes B/C/E | Version 4 is exercised as an error. | Check positive reception, both version-specific intervals above, and one tick before and at the resulting boundary. Keep a separate unsupported-version case. |
| High · [BPv7 §5.6](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.6) | Known Age, Previous Node and Hop Count blocks, bad CRCs and unknown flags do not exercise an unprocessable extension block. | Insert a valid unknown extension. Vary preserve, discard-block, delete-bundle and report flags, then check forwarded bytes, delivery and reason codes. Distinguish malformed from unsupported blocks. |
| High · [TCPCLv4 §§4.4 and 7.11](https://www.rfc-editor.org/rfc/rfc9174.html#section-7.11) | Plain sessions, keepalives and restart recovery are present. No positive TLS negotiation or required-policy refusal was found. TLS implementation is required, use is session-dependent. | Compare compatible peers with a peer declining required TLS. Check whether session establishment and bundle transfer occur. |
| High · [TCPCLv4 §5.1.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.1.2) | `BundleTcpResidenceExpiry` forbids unexpected rejection in its scenario. `Tcpclv4Stream` scripts both endpoints around a framer. | Against a real session endpoint, send an unknown message and a second session initialization separately. Check rejection reason and connection disposition. Add unknown critical and noncritical extensions. |
| Profile-dependent · AIS A2-4.6, A3-2 and Annex 7 | No specific exchange found for aircraft 9, UTC 10/11, GNSS 17, extended Class B 19, aids to navigation 21/28, binary 25/26 or satellite 27. No complete repeater flow found. | Prioritize the station types being claimed. For example, verify Message 27 timing and channel selection, then test repeat-indicator increments and suppression of repeated traffic. |
| Profile-dependent · VDES A4-4.19.1 | Priority and blocked transmissions do not prove the optional advance adjustment of a fragment count. | Predict one own AIS conflict in a 14-fragment transfer. If this option is claimed, require 13 announced fragments and no transmission in the conflicting slot. |
| Physical-layer claims · AIS A2-2.3, VDES A3-3, A3-8, A4-3, A5-2.11–13, JANUS §§2.1.3–9 pp. 18–24 | Packet timing, power, modeled errors and decoded fields do not establish modulation, coding or receiver performance. | Use independent symbol vectors for ASM burst generation, satellite coding/interleaving and JANUS hopping and preamble. For AIS compare modulation and spectral behavior against reference measurements. Keep these separate from packet-level acceptance. |

For a packet-level simulator, start with the exchanges and state changes above. Require waveform evidence only for claims at that level. For random access, deterministic traces establish eligibility and selected examples. Add repeated independent seeds with a prespecified expected distribution and tolerance for any statistical claim.

## Test quality and independence

- **Duplicate coverage.** `M20922VdeTerModeCapacity.test` and `M20922VdeTerModeSignaling.test` are byte-identical. `M20922VdeTerModeTransition.test` differs only at line 21 and includes their variant 0. The shared helper checks 215 and 683 bytes and the mode switch. Retain the combined scenario and use separate files for capacity boundaries or signaling faults only if they add distinct inputs.
- **A proxy with a stronger companion.** `M13716AisSlotReuse.test` lines 15–18 show that both ships receive Message 20 and only the distant vessel transmits positions. They cannot identify the slot used. `M13716AisIntentionalMobileSlotReuse.test` lines 107–142 checks the candidate set and actual transmission in the selected slot. Keep the two claims separate.
- **Assertion-dependent evidence.** 147 files contain at least one inline `ASSERT(` call. The count excludes shared headers and does not imply 147 ineffective tests. In `JanusContentionProbability_1.test` lines 9–15, the loop uses the tested limit, the comparison lives inside the macro and the success message is unconditional. Check the limit against 8 independently. If assertion-disabled runs are intended as acceptance evidence, keep indispensable comparisons active in them. The audit did not establish the build mode.
- **Numerical false positive.** `AcousticDoppler_1.test` lines 34–37 accepts a NaN result because the greater-than comparison is false. Require a finite result as in `AcousticSspPropagation_1.test` line 70. `MaritimeHybridEnergy_1.test` lines 26–33 checks positivity only. A tenfold error could pass.
- **Strong examples.** `AisClassBSoCadence_1.test` varies congestion and turns across speed boundaries. `JanusBackgroundEstimation_1.test` checks equality and adjacent floating-point values at the 3 dB boundary. ANEP-87 §2.2.1 pp. 26–27 leaves the exact estimator open. `BundleDeliveryReport.test` lines 156–209 compares complete administrative bytes in six cases and tracks fragment extents. `MarineVdeTerGateway.test` lines 140–159 and 229–258 observes actual data, acknowledgement addresses, channels and retry outcomes.

## Follow-up against local indexes

The inventory still matches all 364 test paths at the reviewed revision. This follow-up checks selected findings and leaves the original classifications intact. Page numbers below count physical PDF pages.

- **VDES.** M.2092-2 A3-4.3.6 (pp. 40–41) supports the reservation concern above. Its note on intentional reuse leaves the M.1371 edition unspecified. A3-1 (p. 36) explicitly identifies M.1371-5 Annex 7 for optional carrier sensing. Keep these cases separate.
- **Byte order.** A4-4.5 (p. 74) specifies most significant byte first. Its citation points to M.1371-5 Annex 1, but §3.3.7 appears in Annex 2 (pp. 46–47). In `M20922VdeTerTbbEncoding.test` lines 12–32 the independent prefix `00 00 00 0b 00 03` for start 11 and lifetime 3 would detect byte reversal. This supports the direct wire-format rating. It does not establish physical transmission bit order.
- **DTN.** RFC 9171 §§4.1 and 4.3.2 support the array versus byte-string distinction above. §5.6 step 4 (pp. 29–30) makes deletion take precedence over discarding an unknown block. Include both flags together. RFC 9174 §5.1.2 (p. 34) distinguishes an unknown message type from an unexpected known message. Check the actual rejection reason in each case.

## Source register

| Source | Verification and scope |
|---|---|
| [ITU-R M.1371-6, February 2026](https://www.itu.int/rec/R-REC-M.1371-6-202602-I/en) | Local `ardora-standards/source/itu/itu-r-m1371-6.pdf`. `process-standards` reports a fresh 156-page index. PDF SHA-256 prefix `126025db40f5` matched the ITU download. Used indexed clauses and Tables 1–2. |
| NATO ANEP-87 Edition A Version 2, February 2024, STANAG 4748 | Local `ardora-standards/source/nato/ANEP-87 EDA V2 E.pdf`, indexed as `anep-87-a-v2`. Fresh extractor and 108 fresh pages, SHA-256 prefix `dc198a479157`. Used §§2.1–2.2 and Annexes A–E, including visual verification of the Annex E formulas. |
| [ITU Radio Regulations 2024, Vol. 2, Appendix 18](https://search.itu.int/history/HistoryDigitalCollectionDocLibrary/1.49.48.en.102.pdf#page=332) | Indexed PDF pages 332–337 only. Checked AIS 1/2 at 161.975/162.025 MHz and ASM 1/2 at 161.950/162.000 MHz against `M13716AisBinary8ApplicationReception.test` and `AsmAccessTestSupport.h`. |
| [ITU-R M.2092-2, February 2026](https://www.itu.int/dms_pubrec/itu-r/rec/m/R-REC-M.2092-2-202602-I%21%21PDF-E.pdf) | Indexed all 159 PDF pages, focusing on Annexes 3–6. |
| [ITU-R M.1371-5](https://www.itu.int/rec/R-REC-M.1371-5-201402-S/en) and [M.1084-5](https://www.itu.int/rec/R-REC-M.1084-5-201203-I/en) | Indexed 148 and 14 pages respectively. Use the former for dated references and the latter for Annex 4 channel designators. |
| [RFC 9171](https://www.rfc-editor.org/rfc/rfc9171.html) and [RFC 9174](https://www.rfc-editor.org/rfc/rfc9174.html) | Indexed 53 and 62 PDF pages respectively. Plain text in `standards/RFC`. |
| NMEA / IEC 61162-1 | Literal AIVDM/AIVDO sentence checks only. No edition-specific conformance assessment. |

The initial review used Sol 6.2 and Terra 6.1 at default effort. The second pass used Sol 6.2 medium and Terra 6.1 high. The latter checked model-test line ranges and selected assertions without independently repeating every model review.
