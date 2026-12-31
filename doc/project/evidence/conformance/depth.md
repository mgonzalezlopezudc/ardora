# ARDORA verification targets

All seven profiles meet **survey** depth. The review identifies the
governing editions, maps the selected claims to [source decisions](../standard/inventory/README.md)
and separates legacy behavior below. The [campaign](../../audit/campaign/README.md)
has stronger evidence for individual paths. None of the seven inventories
yet establishes a complete set of mandatory normal cases and boundaries
with a verdict on each. A count of passing scenarios alone cannot justify
**core** depth.

For **edge**, cover the prohibitions and faults as well. **Dynamics**
also requires timer and feedback measurements with independently derived
tolerances. The targets in [depth.csv](depth.csv) apply only to the named
role and configuration. An observed failure can contribute to depth.

## AIS

For [M.1371-6](../protocol/ais/standards.md), compare Class A clock selection
and transmission phase through source loss and recovery. Vary onboard UTC
independently of the shore source. At a shore receiver, pair Messages 4
and 20 from the same foreign base and bracket 120 nautical miles. Compare
random access with authorized fixed access to the same reserved slots
(I2C-085). The [shore controls](../model/ais/qualification.md#range-and-expiry-at-a-shore-station)
bracket the limit at adjacent encoded latitudes and compare one- and
two-minute reservations in the next frame. Exact equality, the expiry
instant and the full clock transition matrix remain open.
The [switching checks](../model/ais/qualification.md#switching-between-channels)
cover one to three slots on both channels. The [drill service](../model/ais/qualification.md#application-receipts)
separates application confirmation from link success.
Use M.1371-6 for this profile. Earlier editions cited by VDES do not
replace the Class A rules here.

## VDES ASM

Under [M.2092-2 Annex 3](../protocol/vdes/standards.md), measure the first
eligible broadcast after the preceding transmission ends. Bracket each
load threshold and check the occupied-slot count, access draws and actual
departure. Keep the fractional probability profile separate from the open
interpretation of Table 19 (V3A-061). Annex 3 cites M.1371-5 for
optional carrier sensing. The [source review](../model/vdes/source-review.md)
identifies unresolved access and waveform boundaries. The [Link ID comparison](../model/vdes/qualification.md#training-and-link-identification) extends to [ideal symbols and baseband samples](../model/vdes/qualification.md#ideal-baseband) for selected modes. [Separate ramp traces](../model/vdes/qualification.md#ramp-timing-and-scrambled-spectrum) check duration and power. Radiated accuracy remains open.

## VDE-TER

For M.2092-2 Annex 4 simplex service, follow the ship's request through the
shore grant, renewal and release. Measure the first and last eligible slots,
vary renewal timing and keep retry exhaustion distinct from fresh access.
The [terrestrial evidence](../model/vdes/qualification.md) describes the
configured slot grid and recovery controls. [Interleaved shore transfers](../model/vdes/qualification.md#terrestrial-segment-types-and-transactions)
exercise ID rollover with two vessels in the unsigned profile. Use the edition-specific
M.1371-5 byte-order reference identified in the VDES profile. The
packet and optional bit encoder checks leave signaling and block
boundaries open for the full selected mode set.

## VDE-SAT

Under M.2092-2 Annex 5, compare the selected satellite with a rival and a
legitimate change of grant. Check the ship's channel, each fragment and the
recipient of the completed transfer (V5S-036). For downlink loss, distinguish
current status from history and bound actual retries independently of the
interpretation of a final loss report (V5S-004). See the
[paired controls](../model/vdes/qualification.md#asm-retries-and-satellite-transfers).
The [coordinated profile](../model/vdes/qualification.md#coordinated-satellite-grants)
assigns distinct training codes to the two downlinks. When both use SS0
and their paths coincide the ship can still accept a rival grant.
The [fragment comparisons](../model/vdes/qualification.md#satellite-fragment-boundaries)
isolate both two-fragment boundaries on one addressed uplink and downlink.
[Live grants](../model/vdes/qualification.md#cancellation-and-replacement-with-outstanding-data)
separate cancellation from replacement while uplink data is outstanding.

## JANUS

Use [ANEP-87 A v2](../protocol/janus/standards.md) with packet version 4.
Compare the baseline bytes and tone sequence with independent vectors,
then vary busy windows through the contention limit. Check detection,
backoff and the time of transmission or drop. The
[Band B comparison](../model/janus/campaign.md) controls for chip rate.
The [edition comparison](../model/janus/edition-comparison.md) separates
the superseded A v1 schedule from A v2 Annex E legacy reception. The
full access and detector boundary matrix has yet to be reconciled.
Cargo and physical modem performance have separate scope.

## BPv7

For the [RFC 9171 profile](../protocol/bpv7/standards.md), follow each
bundle identity through dispatch, forwarding, reassembly and expiry.
The [origin cases](../model/dtn/origination.md#whole-bundle-wire-options)
compare X-25 output and repeated age and hop updates through expiry.
The [local clock and registration cases](../model/dtn/origination.md#local-clock-accuracy)
distinguish the two age sources and compare abandonment with deferral.
Leave a gap for one identity while completing another. Check each retention
constraint and the delivered bytes (BP5-069, BP5-092 and BP5-093). Compare
default suppression with [opt-in reporting](../model/dtn/origination.md#reserved-return-capacity)
for three and four reserved opportunities and shorten each contact by one tick. BP5-006 also
requires a deployment decision about traffic risk and return capacity.
[Producer cancellation](../model/dtn/operating-policy.md#canceling-a-queued-transmission-bp5-098) covers waiting bundles. Records retained after submission need separate checks. The
[profile review](../model/dtn/profile-review.md) identifies missing
origination and disposition cases. It includes preferred CBOR width
comparisons and [one next hop](../model/dtn/profile-review.md#age-hop-count-and-forwarding)
with two adapters, plus a final refusal on a single selected path. Use the RFC 9713 administrative
record update and the RFC 9758 IPN rules where applicable. Earlier
codec-only exclusions in the C1 record describe that historical stage.

## TCPCLv4

Under RFC 9174, compare active and passive endpoints using the fixed peer
profile. Exercise valid and refused session negotiation, segmentation,
interrupted transfers and reconnection. Repeat with mutual TLS and verify
the peer identity on each new connection (TC4-058). The
[qualification report](../model/dtn/tcpclv4-qualification.md) distinguishes
independent wire observations from tests using two ARDORA endpoints.
The [HDTN comparison](../model/dtn/hdtn-qualification.md) checks both segment limits and server-authenticated TLS. The restart comparison covers a new active connection. The [path controls](../model/dtn/tcpclv4-qualification.md#certificate-path-and-subject-controls)
check selected certificate constraints. [Peer exchanges](../model/dtn/tcpclv4-qualification.md#certificate-version-and-negotiated-parameters)
also check the leaf version, role purpose and negotiated TLS parameters.
[Paced writes](../model/dtn/tcpclv4-qualification.md#local-write-boundaries) cover refusal and termination during submission. The [PKIX and BCP 195 reviews](../model/dtn/tls-policy-review.md) remain open. RFC 9174 governs this
profile and distinguishes it from the version 3 protocol in RFC 7242.
