# Review of the remaining 29 partial requirements

**The Class B SO radio used a nearby vessel’s reserved slot for both
Message 6 and Message 12.** At seed 5 the vessel decoded the announcement
for slot 4954 on AIS 1. It had free alternatives 4951–4953 and used 4954.
Both messages produced the same result in debug and release.

ITU-R M.1371-6 Annex 2 §3.3.1.2 recommends free candidates specifically
for Class B SO Messages 6, 8, 12 and 14. The general intentional reuse
procedure in §4.4.1 allows available slots to bring the count to four.
Three free candidates rule out the no-candidate exception here.

## Reproducing A23

Run each comparison from the repository root. Each command currently
exits with a test failure at the radio slot comparison.

```sh
MODE=debug audit/conformance-current/check-a23 6
MODE=debug audit/conformance-current/check-a23 12
MODE=release audit/conformance-current/check-a23 6
MODE=release audit/conformance-current/check-a23 12
```

The [runner](check-a23) selects run 15 or 19 from the
[access fixture](../../tests/protocol/ais/M13716AisBinary8ClassBSoAccess.test).
The ordinary selection keeps the original 15 cases and six new controls.
In the exploratory trace, when the reserving station supplied no position,
both addressed messages used 4953. When the station was beyond 120 NM,
both used 4954, which §3.1.6 treats as free. With a late reservation
they used 4955. Move the two diagnostics into the ordinary selection
once the sender avoids the nearby allocation.

Severity is high for the potential radio conflict. Confidence is high
for the observed slot and the decoded reservation. The fixture injects
the reservation without transmitting a competing burst in slot 4954,
so it does not demonstrate a collision or establish an implementation
cause. This review used test sources and standards only.

## DTN reporting

The relay received the intact private extension with the report flag
set and reception reporting enabled. It retained the block and forwarded
the exact bytes, yet generated zero reception reports. The disabled
control forwarded the same bytes. RFC 9171 §5.6 step 4 recommends a
reception report with reason 11 in the enabled case. The generator
counter and the absence of a submitted report are separate observations.

When the block checksum changed by one bit the relay counted a refusal,
held no forwarding record at 500 ms and generated zero deletion reports.
Section 5.6 step 3 requires deletion for an unintelligible block during
reception. Section 5.10 recommends reporting when requested and enabled.
Neither the counter nor the lack of a record identifies the exact
processing stage or internal deletion reason.

Case 18 of [BundleHopLimitReport](../../tests/protocol/dtn/BundleHopLimitReport.test)
records the relay’s current suppression as a local regression. It would
reject a relay following the recommendation. Treat this as a high priority
test limitation with high confidence. When changing the reporting policy,
replace that expectation with a check of the actual reception assertion,
reason 11, subject and destination at the relay and recipient. Case 20
changes the checksum of case 17, whose block reporting flag is clear.

## What the tests now establish

The [decision table](round29.csv) covers every requirement that was partial
at `2b3d5699`. Five met the stated scope. That brings the total to 147
covered, 24 partial, six outside the selected profile and one awaiting
licensed text. The [fixture review](round29-review.csv) links the 25
reviewed fixtures to the relevant clauses and comparisons. Line numbers
refer to the test itself unless a helper or network file is named.

| ID | Evidence for coverage | Limit |
|---|---|---|
| A33 | With no busy signal, a decoded reservation at 2268 displaces the first Class B CS transmission. A reservation at 2664 leaves it at 2268. The busy controls exercise every prefix of ten candidates. | The seeded runs exercise exclusion and ordering. They cannot establish statistical uniformity. |
| A54 | For both addressed services, sequence 1 completes. Its acknowledgment arrives again during sequence 2. The sender retries after at least four seconds and completes on the matching acknowledgment. | The receiver cannot distinguish two acknowledgments identical in all transmitted fields. |
| V12 | A contested opening moves the scheduled ASM chain from 2250 to 2251. Single nonperiodic messages, blocks and periodic traffic have separate controls. | Avoiding slot 2443 in a later three-slot block leaves the multi-slot first-access question in V08 open. |
| V51 | After the last acknowledgment, 176 occupied and 24 unused positions consume the 200-burst window. Renewals from 6 to 13 permit respectively 0, 10, 40, 70, 100, 130, 160 and 176 retries. The fixture checks order and bytes. | The logical channel and Link ID remain fixed throughout continued allocation. |
| V58 | All six terrestrial ASM modes use both frequencies. The tests compare the 16 kHz bandwidth, burst duration at 9600 symbols per second and received payload bits. | This covers the modeled radio parameters. Waveform coding needs separate evidence. |

The controls also clarify three partial results.

* **V13** separates radio emissions from packets passed up by the receiver.
  Moving one burst across the 2250-slot boundary changes the observed
  count from 224 to 225 and the quiet interval from one second to two.
  Single-slot traffic cannot distinguish counting packets from counting
  occupied slots.
* **V55** checks both directions of interference. At 1 km the terrestrial
  monitor decoded all 89 acknowledgments in each configuration. With
  co-channel traffic the satellite retransmitted the same bytes and
  the ship sent current masks `ff` then `fe`. With 200 kHz separation the
  ship sent only `fe`. One power and distance cannot define a general
  threshold for harmful interference.
* **V64** uses four radios with distinct satellite identities and bulletin
  payloads. Each isolated payload reached the ship intact. During overlap
  the receiver indicated both spreading codes but delivered zero intact
  bulletins out of two and zero out of four. The four-radio comparison
  used identical start times and then successive 1 ms offsets. Both builds
  gave the same results. The test checks the isolated bytes, identities
  and acquisition masks. It logs the overlap counts so improved decoding
  can pass. Annex 6 §5 makes detection dependent on modulation and coding.
  A two-bit mask cannot establish independent detection of four sources.

## Review and execution

GPT 6.2 Sol at medium effort and GPT 6.1 Terra at high effort reviewed
test sources and the cited standards independently. The final review
included the helper changes for satellite reception and ASM timing.
The coordinator checked the disputed comparisons and ran the fixtures.
The [fixture review](round29-review.csv) classifies 14 contributions as
direct, ten as partial and one as indirect. Direct contributions can
establish a narrow comparison within a broader partial requirement.
For example, the slot map can reject every invalid five-slot start
without demonstrating that a terminal consults it before transmitting.

The ordinary Message 8 silence checks are specific to the configured
access policy. A station choosing a legal free slot could fail them.
The two separately selected A23 failures instead compare the actual
transmit slot against the decoded reservation and the free alternatives.

The [36 assertion groups](round29-groups.csv) separate the verdicts for
both builds. Of these, 23 are effective for their stated comparison,
nine partial, two indirect and two overrestrictive as standards checks.
The 14 findings include the two separate Message 6 and 12 failures as
one finding about the same selection rule. Requirement IDs in the
finding column link to the remaining checks in the decision table.
The three named findings cover the A23 slot choice, the Message 8
silence expectation and B16 report suppression. Group contributions
compare only the 25 fixtures reviewed here. The full requirement
decisions also use earlier evidence.

At test revision `559b0f706c02f66d4adad8d7e68c32f65dce8dc8`, the inventory
matched 404 tracked native fixtures. Each passed individually in debug
and release with zero skips. Fixtures affected by subsequent helper
edits during the replay were rerun in both builds. The 19 supplemental
DTN checks passed in each build. The separate A23 diagnostics failed
twice per build, once for each message type. The project checks passed,
including 11 evidence checks and two validation tests.
