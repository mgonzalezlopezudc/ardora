# Which obligations do the radio tests distinguish?

The review separates the rules for choosing a clock from those for
keeping it, and the rules for measuring channel occupancy from those
for limiting transmission. This split matters because a station can
meet one obligation and fail the next. The [release report](README.md)
gives the new results and [reproduction guide](reproduce.md) identifies
the builds. All line references below use the tagged source.

Three independent readings preceded reconciliation. The standards
review used only primary texts. The implementation review used those
texts and production code, while the black-box review used the texts,
fixtures and test helpers. The two standards and fixture reviews used
gpt-6.2-sol at medium effort and the implementation review used
gpt-6.3-astra at medium effort. The additional experiments and
interpretations below are the lead reviewer's work.

## VDES application-specific messages

Read [M.2092-2 Annex 3](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en)
§§5.3–5.3.1 with §§6.3.1 and 6.5.2. The general recommendation to
relieve congestion leads to specific mandatory limits. A low channel
load never suspends the mobile duty limit.

Production references are relative to [the ASM directory](https://github.com/mgonzalezlopezudc/ardora/tree/507128a0/src/ardora/linklayer/vdes/asm).
The [native fixtures and helpers](https://github.com/mgonzalezlopezudc/ardora/tree/507128a0/tests/protocol/vdes)
use an unconditional exception in `AsmCheck.h` for their observable checks.

| Obligation | Implementation at the tag | Comparison and remaining limit |
|---|---|---|
| V13a. Count detected ASM slots separately on each channel over the last 2,250 slots. | `AsmMac.cc` 522–555 ages separate sets and inserts each occupied slot once. | `M20922AsmLoadWindow` runs 0–7, `AsmAccessTestSupport.h` 712–723, 762–769 and 995–1016. Distinguishes weak arrivals, overlapping window edges and multi-slot occupancy. The new third departure exercises the second channel's quiet time. |
| V13b. Use the percentage occupied rather than a packet count. | `AsmMac.cc` 511–519 compares occupied slots multiplied by 100 against integer thresholds. | Multi-slot controls distinguish packet counting at the threshold. Only the resulting tiers are observed. Try equal-power non-ASM arrivals on the same carrier because the detector uses bandwidth, frequency and sensitivity before decoding. |
| V14a. Limit ordinary mobile transmissions to 50 slots per channel in any minute. | `AsmMac.h` 155–160 and `AsmMac.cc` 438–480 check the history for every slot of a burst. | `M20922AsmQuietTime` runs 0–4 and `M20922AsmChainQuietAndDuty` variants 0–3. `AsmAccessTestSupport.h` 1018–1037 checks the 51st single slot. `AsmMitdmaTestSupport.h` 405–439 checks the rolling limit with a chain. Drive 49 previous slots and a two-slot burst as the oldest slot expires. Repeat on ASM2. |
| V14b. Allow up to 22 additional slots for addressed retries. | `AsmMacMitdma.cc` 186–197 sums the actual retry blocks before admitting the chain. | `M20922AsmRetryAllowance` runs 0–6, `AsmDeliveryTestSupport.h` 174–300. Checks 22 versus 23 or 25, cumulative 10+12 versus 10+13 and a mixed 30+22. A station-wide budget could survive ASM1-only trials. Test simultaneous eligible traffic on both channels. |
| V14c. Limit the same data to three retransmission attempts. | `AsmDelivery.cc` 77–80, 176–179 and 273–276 account for retries per exchange. | `M20922AsmRetransmission` runs 0–6, `AsmDeliveryTestSupport.h` 571–629. Persistent block loss produces three retries. Separate a later new transfer from a fourth attempt on the same exchange. |
| V15a. Wait after the standalone transmission or the last block of a linked chain. | `AsmMac.cc` 498–519 applies a delay proportional to occupied slots. | The chain and single-burst fixtures observe actual departures. Early internal selection followed by a delayed departure could pass. Change candidate occupancy between completion and the end of quiet time. |
| V15b. Apply factors 1, 2 and 3 according to Table 21. | `AsmMac.cc` 518 includes both equalities in the middle tier. | `M20922AsmQuietTime` checks 224/225 and 675/676. The injected lower-bound error caused a departure at 61.04 s with a minimum deadline of 62.025833333333 s. The exact first-slot expectation is specific to the fixture. |

## AIS synchronization

M.1371-6 Annex 2 §§3.1.1.3–4, 3.1.3.4.3 and Tables 9 and 19
distinguish the transmitter's advertised nine-frame count from the
receiver's 40-second qualification window. The [AIS source](https://github.com/mgonzalezlopezudc/ardora/tree/507128a0/src/ardora/linklayer/ais)
and [fixtures](https://github.com/mgonzalezlopezudc/ardora/tree/507128a0/tests/protocol/ais)
use different observations for these two clocks.

| Obligation | Implementation at the tag | Comparison and remaining limit |
|---|---|---|
| A03a. With UTC unavailable, prefer a base with two recent reports and the highest advertised count. | `AisMac.cc` 527–541, 663–678 and 714–729. | `M13716AisSynchronizationSourceSelection` 189–206 and 263–276 checks acquisition. Diagnostic run 1 exposes stale ranking after acquisition. |
| A03b. Prefer the lowest MMSI on equal counts. | `AisMac.cc` 671–678 and 742–754. | Selection cases 2 and 20 reverse arrival order. Repeat the new incumbent update with a tie in which the runner-up has the lower MMSI. |
| A02. Stop using a base with fewer than two reports in the last 40 seconds. | `AisMac.cc` 346–352 and 698–703 schedule expiry from the older report. | `M13716AisSynchronizationSourceLoss` 123–184, cases 5–11, correlates radio and MAC observations before, at and after expiry. Cases 1–3 sample later and cannot rule out a transient acquisition at the exact boundary. |
| A01a. When no base or UTC-direct source exists, a state-3 station must use an available state-2 source. | `AisMac.cc` 714–758 distinguishes relays from mobile semaphores. The comparison at 671 skips a change from the incumbent. | Selection cases 7 and 15 and the new runs 4–7 distinguish equal outgoing state bits by phase. Run 5 retains the demoted relay. Both contenders have two recent reports, so this finding is independent of one-report eligibility. |
| A01b. Limit indirect base synchronization to one hop. | `AisMac.cc` 724–727 treats a state-3 Class A peer as a potential mobile semaphore. | A phase check can identify the selected sender but cannot establish its actual upstream clock. Add a live chain and remove the direct base from the last station's view. |
| A03c. With UTC and base reception unavailable, prefer the qualified mobile semaphore with highest count, breaking ties by MMSI. | `AisMac.cc` 671–678 and 714–729 rank qualified peers. | Selection 206–211, 247–258 and 309–310 exercise scripted rivals. Change the incumbent's advertised count without refreshing the runner-up. |
| A03d. Advertise the distinct station count for the last nine frames in the applicable SOTDMA submessage. | `AisMac.cc` 843–849 and `AisMacRenewal.cc` 238–246. | `M13716AisReceivedStationCount` 17–41 requires 0, 1 and 2 on shore reports. Vary mobile receptions across 540 s and require each of timeouts 3, 5 and 7. Check that timeouts 2, 4 and 6 carry slot numbers independently. |

## Other sections to review

Three checks illustrate why an empty entry in the section index deserves
investigation before calling functionality missing. These are targeted
source readings outside the eight-fixture campaign.

* **Ship priority.** M.2092-2 A1-2.6 requires AIS before ASM before VDE.
  A6-2.1 also recommends protecting AIS reception. The coordinator's
  `admit` method (lines 108–125) records late conflicts when a burst has
  already started. `EquipmentTestSupport.h` 736–755 checks queued and
  late cases separately. Test the receive recommendation independently
  with a packet that reaches the ship while its transmitter is active.
* **Waveform-dependent CRC.** A2-1.2.5 makes satellite Link ID 20 an
  exception to the usual CRC-32 rule. `AsmFrameCodec.cc` 34–50 and
  `M20922AsmFrameEncoding.test` 45–86 supply ASM evidence. Verify
  applicability of Link ID 20 before making a claim about satellite
  CRC-16. The ASM vectors alone cannot establish that claim.
* **BPv7 fragmentation.** RFC 9171 §5.8 permits splitting eligible
  bundles. Once split, the fragments must preserve identity, reconstruct
  the original bytes, carry extents and fragment flags, and refresh a
  primary CRC when present. For a whole or zero-offset parent, all
  extensions must appear at offset zero. Each flagged block must also
  appear on every child. Other placement depends on the block type.
  At the tag, `BundleEncoding.cc` 937–950 emits a primary and payload
  block, and `BundleEncoding_1.test` 595–614 distinguishes plain fragments
  from unsupported extension-bearing inputs. Track these rules separately
  from reassembly under §5.9. The [subsequent private-block profile](https://github.com/mgonzalezlopezudc/ardora/blob/9aad1438/doc/project/evidence/protocol/bpv7/standards.md#plain-fragments-with-opaque-private-blocks)
  requires a fresh review of its narrower block range and forwarding paths.
