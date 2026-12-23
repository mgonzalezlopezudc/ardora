# Review of the remaining 24 partial requirements

**The two Class B SO failures now pass, and the relay sends the requested
unsupported-block reception report.** Three requirements move to covered
within the selected profile. B16 concerns handling unsupported blocks,
V08 concerns eligible transmission slots and V13 concerns channel load.
Of 178 requirements, 150 are covered, 21 have partial evidence, six are
outside the profile and one lacks accessible source text.

Four stricter comparisons still fail in each build. They concern **when an
AIS report changes its advertised synchronization state** and **whether
an ASM transmitter announces the next queued message**. The observations
below explain why neither establishes a mandatory-rule violation on its own.

The [24 decisions](round24.csv) give the clause, observed comparison and
remaining check for every previously partial item. The [22 fixture
reviews](round24-review.csv) include 18 edited tests and four tests evaluated
through shared helpers. Fixture 249 checks scheduled ASM repetition under
V19. It is included to distinguish that behavior from repeating AIS under
V22 and does not add a priority item. The [37 assertion groups](round24-groups.csv)
separate effectiveness, relevance and the contribution of related tests.
An effective check can cover only one part of a requirement.

## What changed in the model

### A23 · Class B SO free slots

The [previous review](round29.md) exposed reuse of slot 4954 when slots
4951–4953 were free. ITU-R M.1371-6 Annex 2 §3.3.1.2 recommends free
candidates for Class B SO Messages 6, 8, 12 and 14. With three alternatives,
the exception for no available candidate does not apply.

The addressed service path now applies the free-slot rule both when
building the candidate list and when rechecking a pending transmission.
Other service traffic keeps its existing policy. The [access test](../../tests/protocol/ais/M13716AisBinary8ClassBSoAccess.test)
includes runs 15 and 19 in its ordinary 23 runs again. Both pass separately
with [check-a23](check-a23) for Messages 6 and 12. The Message 8 test
allows refusal or transmission in an eligible slot when few candidates
remain. Requiring silence would exclude a valid transmission. No mobile
Message 14 submission is exercised, so A23 remains partial.

### B15, B16 and B20 · Bundle processing

RFC 9171 §5.6 step 4 distinguishes the request to report an unsupported
block from the instructions to remove the block or delete the bundle.
The relay previously suppressed the requested reception report even with
reporting enabled. It now tracks requests through block removal, stops
counting at a deletion instruction and validates integrity before acting.
The endpoint exposes the reception reason, including reason 11 for an
unsupported block.

In [cases 17–24](../../tests/protocol/dtn/BundleHopLimitReport.test),
the controls vary the request flag, reporting policy, CRC, removal and
deletion. Case 23 enables the reception report alone. Case 24 enables
both reports. It checks two independent wire records, reception before
deletion, the same subject and event time, separate sequence numbers and
endpoint indications. That serialization and order describe this model.
The two reports do not establish support for combined assertions.

A corrupted block produces no unsupported-block report. This does not
distinguish refusal before admission from deletion with reason 8 (B15).
For B20 the [retention test](../../tests/protocol/dtn/BundleTrafficPared.test)
observes the subject at 299 ms and its absence at 302 ms. After each of
two replays, it samples one tick and one millisecond after actual ingress.
A missing forwarding record cannot prove removal of every independent
retention constraint.

## What the other tests establish

| Area | Observation | Remaining distinction |
|---|---|---|
| V07, V08 | Eight candidates transmit where seven defer. In coded and uncoded chains, contest the opening and each position of the three-slot continuation. A free first slot cannot hide a later reservation on both AIS channels. | M.2092-2 Annex 3 §6.4.1 specifies a single-slot MITDMA opening. Testing a multi-slot opening there would invent a requirement. Live competition among all five priorities remains open. |
| V11, V13 | Two startup sources with the same session shift first transmission from 2250 to 2251 to 2252. Replacing four short bursts with two blocks preserves the 224/225 occupied-slot threshold despite two fewer packets. Quiet time changes from one to two seconds. | Slot exclusions alone cannot prove a source directory. Window rollover and multi-slot accounting are tested separately. A burst straddling the cutoff would exercise both together. |
| A06, A09, A47, A56 | Check RF duration and buffer allowance, channel parameters, zero and extended slot increments and refusals at 19 plus 2 and 20 plus 1 slots. | Scripted crossing and extreme increments exercise the receiver. Sampled modulation, autonomous crossing and Message 14 admission remain open. |
| V22, V24, V47 | Check presentation at two ranges, independent fragment numbers through 65535 and guard positions around minute rollover on six custom maps. | Automatic AIS repetition, remaining packet layouts and actual admission on every map need distinct evidence. |
| V42, V48, V62 | At the same frame activation, ranks 37 and 38 of 69 select offsets 55 and 56. Two decoded ACK histories retain different masks. Paging vectors vary capability and channel quality independently. | Candidate list construction, concurrent downlink histories and a simplified terminal generating capability 0x21 remain unobserved. |
| V55 | The terrestrial monitor receives all 89 frames at each of 1 km and 10 km with satellite data disabled, co-channel and separated by 200 kHz. The co-channel satellite loss changes the acknowledgment mask and triggers a retry. | Zero extra terrestrial packet loss is a fixture criterion. The two ranges do not establish a general harmful-interference threshold. |
| V64 | Rotate the sole SS1 transmitter through four positions against three SS0 radios at a correlation threshold of 0.2. An all-SS0 control removes that bit. | Every transmitter can affect the result. Two code bits cannot establish four simultaneous acquisitions. Four decoded payloads would be a different claim. |
| B05, B23 | Compare admission and refusal counts for mixed and missing CRCs. Verify timed and untimed reason 11 reports for whole bundles and fragments, including source and extent. | The local profile rejects an unprotected CRC-zero payload and combined status assertions. RFC 9171 permits those forms. |

## Separate diagnostics

From the repository root, run each comparison independently. The loop
continues after a failed test so every case is visible.

```sh
for mode in debug release; do
    for case_name in A02-tick A02-10ms V18-coded V18-uncoded; do
        MODE=$mode audit/conformance-current/check-boundary "$case_name" ||
            echo "$mode $case_name failed"
    done
done
```

The [runner](check-boundary) selects one ordinary scenario in a temporary
fixture and requires one additional output line. The four failures per
mode are missing-line comparisons. In a separate control, requiring the
observed value instead verifies that logging and scenario selection work.

* **A02** · With expiry measured from the first of two receptions, the
  transmitter advertises state 2 one tick before expiry, one tick after
  expiry and 10 ms after expiry. One slot later it advertises state 3.
  The two strict checks require state 3 at the earlier post-expiry times.
  The RF timestamp does not date preparation of the communication state.
* **V18** · Both queued transfers complete in each coding mode. The first
  message ends with zero increment and zero span. The ordinary fixture
  compares any announced slot with the actual next transmission. The
  separate checks also require an announcement. M.2092-2 Annex 3 §6.4
  recommends allocating queued transmissions. Establish the scheduling
  conditions before treating absence as a violation.

## Review and verification

The baseline was `bb8e864e`. The tested source and fixture revision is
`3a85c4ec`. Standards and test sources determined the
coverage decisions. Implementation investigation was confined to the AIS
access and bundle-processing issues above. Independent static reviews
used GPT 6.2 Sol at medium effort and GPT 6.1 Terra at high effort.
The final DTN review rechecked the arrival-relative probes, the two-report
case and subject identity. The ASM review prompted a free-opening control
with the worse tier in the second or third slot.

The [fixture inventory](tests.csv) records the ordinary debug and release
results. The [execution table](README.md#execution-evidence) separates
the native fixtures, supplemental DTN cases and strict diagnostics.
