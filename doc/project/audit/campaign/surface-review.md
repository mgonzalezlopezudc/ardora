# AIS and VDES decision review

At `37531b93`, all 992 mapped AIS and VDES decisions awaiting review
had at least one candidate fixture and at least one candidate production
source. The campaign associates a decision with an implementation
statement, which can span several features. A fixture for one such
feature can establish a verdict only if its assertions distinguish the
specific role, trigger and behavior in the source decision.

| Source | Pending decisions | Recommended | Definitions | Permitted | Informative | Distinct statements | Features | Fixtures | Production files |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| M.1371-6 | 594 | 329 | 227 | 22 | 16 | 15 | 9 | 86 | 12 |
| M.2092-2 | 398 | 102 | 249 | 34 | 13 | 12 | 9 | 152 | 20 |

The table counts decisions by source force and counts fixture and
production paths once per source. The nine mandatory implementation
dependencies below have separate profile triggers and belong to the
conditional cohort. Scope follows the [AIS source record](../../evidence/protocol/ais/standards.md)
and [VDES source record](../../evidence/protocol/vdes/standards.md).

## Reproduce the decision register

Run from the checkout root.

```sh
python3 doc/project/enforcement/surface_review.py --baseline 37531b93 exports/surface-review.csv
```

The exporter selects the mapped AIS and VDES decisions pending in the
baseline campaign observations. For each row, the `candidate_paths`
JSON value holds each statement and feature pair with its production
sources and profile boundary, then lists the fixtures and run selections
for each related check. Fixture paths come from the
[fixture ledger](../check-fixtures.csv), and production paths come from
the [radio inventory](../../evidence/conformance/radio.csv). The joins
retain the check and its statement and feature context. The
`campaign_verdict` and `direct_observations` columns read the current
[observations](observations.csv) by explicit decision ID. A blank
`direct_observations` cell means there is no such campaign entry for
that decision. Omit `--baseline` to export the current pending cohort.

For example, A7E-331 asks an interrogating station to use Message 10
for a UTC inquiry. A match on `AIS-C-UTC` also returns a fixture for
periodic Message 4 broadcasts. The discriminating fixture is
[AisUtcService](../../../../tests/protocol/ais/M13716AisUtcService.test).
It checks the peer's receipt of Message 10, both station identities
and the selected channel, then observes the addressed Message 11
response and its absence under the control conditions.

Coverage is particularly easy to overstate when a fixture reaches
packet or encoder output. The [AIS framing vectors](../../../../tests/protocol/ais/M13716AisVhfFraming.test)
check the exact location of an inserted zero across the payload/FCS
boundary and reject a frame missing the zero. They also check opening
and closing flags and distinguish a framing-valid wrong checksum.
These assertions apply to the codec. The independently calculated
[VDES Link 28 block vectors](../../../../tests/protocol/vdes/M20922VdeSatModes.test)
check the polynomial remainder before waveform processing. Changing a
data byte invalidates the old trailer, and the same block decodes with
the corrected remainder.

## Radio implementation dependencies

All nine IDs are marked `implementation` in the
[priority register](../../evidence/conformance/priorities.csv). The
clause locators refer to the local M.2092-2 edition. Each comparison
below starts from the trigger in the source and names the behavior
the existing fixture can help test.

| Decision and clause | Implementation boundary | Candidate comparison |
| --- | --- | --- |
| V3L-025, A3-3.1.1 Table 15 | ASM selects a hard-coded pair at 161.950 and 162.000 MHz in [AsmMac](../../../../src/ardora/linklayer/vdes/asm/AsmMac.cc). The [radio port](../../../../src/ardora/physicallayer/wireless/vdes/AsmRadioPort.ned) listens at those centers. The 50 kHz difference between the assigned channels leaves the 25 kHz channel grid at both settings untested. | [AsmAccessBoundaries](../../../../tests/protocol/vdes/M20922AsmAccessBoundaries.test) observes the two assigned centers. A channel-selection comparison needs an Appendix 18 designator, an adjacent valid center and an invalid assignment at both settings. |
| V4A-183, A4-4.29 | [TransmitSession](../../../../src/ardora/linklayer/vdes/ter/VdeTerTransmitSession.cc) creates an [unsigned segment](../../../../src/ardora/linklayer/vdes/ter/VdeTerUnsignedSegment.cc) with a sequence number, length and payload. The separate pinned-key receive path in [VdeTerMac](../../../../src/ardora/linklayer/vdes/ter/VdeTerMac.cc) verifies bulletin boards. Signed segment origination requires a path that incorporates both endpoint MMSIs in the signature input. | [SegmentTypes](../../../../tests/protocol/vdes/M20922VdeTerSegmentTypes.test) checks the unsigned segment and substitutes the signed discriminator. A signed transmit comparison needs asymmetric source and destination MMSIs and independent checks of both their signature role and their absence from the serialized segment. |
| V4A-198, A4-4.29.1 Table 55 | The same unsigned encoder omits the signed serialization, including the 512-bit signature field and optional Valid Until. | Extend the segment comparison to independently verify the ordered byte input and signature field for both Valid Until cases, with a changed signed field as a rejection control. [SegmentTypes](../../../../tests/protocol/vdes/M20922VdeTerSegmentTypes.test) supplies discriminator controls. |
| V4W-046, A4-4.3 | [configureShore](../../../../src/ardora/linklayer/vdes/ter/VdeTerMac.cc) builds its local bulletin from configured geographic limits. Mobile applicability and overlap handling consume those published bounds. The station-to-station establishment of mutually exclusive service areas is absent. | [OverlappingTbb](../../../../tests/protocol/vdes/M20922VdeTerOverlappingTbb.test) moves a vessel through preconfigured overlapping coverage. Joint establishment requires observing independently configured shore stations converge on mutually exclusive service boundaries and a vessel receiving the indicated service on each side. |
| V4W-047, A4-4.3 | The same shore startup reads its bulletin frame offset and transmission position. The local scheduler advances through logical channel 0 bulletin slots from that fixed plan. [VdeTerMac](../../../../src/ardora/linklayer/vdes/ter/VdeTerMac.cc) | The [shore sharing fixture](../../../../tests/protocol/vdes/fixture/VdeTerShoreSharingFixture.ned) sets staggered bulletin offsets and contrasting allocation lanes in advance. A coordination check needs initially competing opportunities and observations of the resulting LC 0 departures and assignments after the stations coordinate. |
| V4W-123, A4-4.9.4 Table 39 | The [Message 90 serializer](../../../../src/ardora/linklayer/vdes/ter/VdeTerResourceMessageSerializer.cc) writes the complete Terminal Capabilities field as big-endian value 2 and accepts only that value. The simplified-VDE bit has no producing terminal role. | [VdeTerSessionTestSupport](../../../../tests/protocol/vdes/VdeTerSessionTestSupport.h) observes Message 90. Compare the four captured capability octets for actual simplified and ordinary originators. |
| V5W-102, A5-3.10.11 Table 82 | [DataAccess](../../../../src/ardora/linklayer/vdes/sat/VdeSatDataAccess.cc) accepts only Link 21 for uplink data grants. [DataSession](../../../../src/ardora/linklayer/vdes/sat/VdeSatDataSession.cc) builds the 200-bit history mask for the active grant, and retransmission uses the row's assigned mode. An in-session uplink Link ID change has no production path. | [UplinkAckHistory](../../../../tests/protocol/vdes/M20922VdeSatUplinkAckHistory.test) checks loss and retransmission under the selected mode. A changed-mode case needs outstanding acknowledged and missing fragments, a comparison of all 200 mask bits and observation of which data retransmits under the new grant. |
| V5W-113, A5-3.10.18 Table 90 | The [satellite MAC-control serializer](../../../../src/ardora/linklayer/vdes/sat/VdeSatMessageSerializer.cc) preserves the additional RAC modes field. [ShortAccess](../../../../src/ardora/linklayer/vdes/sat/VdeSatShortAccess.cc) limits ship short uplink to one byte and emits Type 33 when acknowledged. The [frame codec](../../../../src/ardora/linklayer/vdes/sat/VdeSatFrameCodec.cc) has no Type 37 dispatch. | Extend [ShortUplink](../../../../tests/protocol/vdes/M20922VdeSatShortUplink.test) with two otherwise matched bulletin configurations. Verify that only the one advertising the additional RAC Link ID permits a variable-length Type 37 departure and its acknowledgment. |
| V5W-115, A5-3.10.19 Table 91 | The unacknowledged branch of [ShortAccess](../../../../src/ardora/linklayer/vdes/sat/VdeSatShortAccess.cc) emits fixed Type 23. The [frame codec](../../../../src/ardora/linklayer/vdes/sat/VdeSatFrameCodec.cc) has no Type 38 dispatch. | Use the same additional-RAC advertisement control and inspect the variable-length Type 38 departure and absence of an acknowledgment. [ShortUplink](../../../../tests/protocol/vdes/M20922VdeSatShortUplink.test) provides the existing fixed-format control. |

These comparisons describe verification work for profiles that exercise
the named trigger. Source inspection established the implementation
boundaries. The export validates the AIS and VDES campaign references
and reads fixture paths and run selections without launching simulations.
