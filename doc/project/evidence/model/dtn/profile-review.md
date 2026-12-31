# BPv7 and TCPCL profile review

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 profile](../../protocol/bpv7/standards.md), [mandatory checks](mandatory.md)

This review compares the listed audit decisions with the implemented research
profile and the archived RFC texts. It identifies implementation boundaries
and existing evidence. Each entry distinguishes paths the model omits from
those that need a stronger test. Full RFC conformance remains open.

## Wire format and endpoint identity

The primary source for these decisions is [RFC 9171 §§4.1–4.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.1).
The [codec](../../../../../src/ardora/applications/dtn/BundleEncoding.cc)
and [wire profile](../../protocol/bpv7/standards.md) define the supported subset.

| Decisions | Implemented behavior and evidence | Limit of the conclusion |
| --- | --- | --- |
| BP4-003 | [Deterministic output](../../../../../tests/protocol/dtn/BundleDeterministicCbor.test) compares literal CBOR heads and independent checksums for primary fields, fragments, canonical blocks, administrative records and protected envelopes. Widths change at 24, 256, 65,536 and 2³² where the field permits. | Security results are fixed inputs. Refragmentation preserves opaque private bytes. The receiver declines legal indefinite inner arrays and rejects indefinite block data as malformed. |
| BP4-019, BP4-021, BP4-109, BP4-117 | [Origin and codec vectors](origination.md#whole-bundle-wire-options) verify X-25 and CRC-32C size, byte order and coverage with zeroed checksum values. | X-25 output applies to the primary and payload of plain whole data. Inner indefinite arrays remain outside the selected grammar. |
| BP4-077 | Endpoint normalization accepts configured `dtn` and `ipn` identities. [BundleIpnEndpointMatching](../../../../../tests/protocol/dtn/BundleIpnEndpointMatching.test) tests three distinct node identifiers and equivalent wire forms. | Unique assignment across nodes is a deployment property. The test does not check two nodes configured with the same or equivalent administrative identifier. |
| BP4-090 | [BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test) checks the eight-field primary with a primary-targeted BIB. [BundleFragmentPrimary](../../../../../tests/protocol/dtn/BundleFragmentPrimary.test) checks four eleven-field outputs with CRC-32C, including offsets 23 and 24 and a fragment ending exactly at the maximum unsigned 64-bit total. | A ten-field CRC-free fragment with a retained BIB reaches the unsupported boundary. Omitting that BIB or adding a checksum item is malformed. Emission of a valid protected fragment remains open. |
| BP4-052 | RFC 9171 §9.6 records `dtn` and `ipn`. Section 4.2.5.1.1 defines the `dtn` scheme. [RFC 9758 §§5–6](https://www.rfc-editor.org/rfc/rfc9758.html#section-5) updates `ipn` representation and interpretation. The [registry and endpoint review](origination.md#matching-endpoint-identities) links the corresponding IANA entries. | This is a specification and registry check for the two supported schemes. The implementation accepts bounded subsets of both schemes. |

## Age, hop count and forwarding

[RFC 9171 §§4.4.2–4.4.3 and 5.4–5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.2) distinguish local clock accuracy, reception or creation time, and the final handoff to a convergence layer.

| Decisions | Implemented behavior and evidence | Limit of the conclusion |
| --- | --- | --- |
| BP4E-014, BP4E-016 | The [origin tests](origination.md#whole-bundle-wire-options) preserve one Age block through two relays, with or without a timestamp. BundleFormat runs 34–36 check absent, duplicate and single blocks. | A zero timestamp requires an Age block even without an explicit request. |
| BP4E-018 | [Origin tests](origination.md#whole-bundle-wire-options) reject limits 0 and 256 and preserve limits 1 and 255 at handoff. | The producer selects a limit. The default omits Hop Count. |
| BP5-025 | [Adapter choice](../../../../../tests/protocol/dtn/BundleAdapterChoice.test) runs 0–2 reverse size eligibility between UDP and TCPCL for one sink. If neither can submit, the relay retains Forward pending until expiry. | The configured route and peer select the same node. This comparison leaves ranking between two simultaneously suitable paths open. |
| BP5-026 | Production TCPCLv4 exists. The [TCPCL qualification](tcpclv4-qualification.md) records independent HDTN exchanges, including a 32-byte ADU delivery. The [paced writer comparison](hdtn-qualification.md) distinguishes transfer acknowledgment from acceptance by the destination service. | Those exchanges do not establish every applicable RFC 9174 wire, session and lifecycle requirement. TCPCL over TCP remains a partial qualification, not an unrestricted interoperability claim. |
| BP5-033 | [Repeated handoffs](origination.md#whole-bundle-wire-options) check local creation and relay residence. BundleFormat runs 5–10 cover UDP submission. | Transit delay outside the known residence intervals is excluded. |
| BP5-037, BP5-038 | [Runs 3–8](../../../../../tests/protocol/dtn/BundleAdapterChoice.test) compare terminal refusal with a full ACK. Each produces a requested reason-zero forwarding report with the transfer outcome time at the remote report-to endpoint. | One selected TCPCL path with [opt-in retirement](../../protocol/bpv7/standards.md#final-tcpcl-refusal) and reserved return capacity. A forwarding report alone cannot prove delivery. |
| BP5-051 | [Local clock accuracy](origination.md#local-clock-accuracy) compares conflicting timestamp and Age values. [BundleTrafficPared](../../../../../tests/protocol/dtn/BundleTrafficPared.test) 9–14 covers zero creation time. | The clock is a local configuration. The profile assumes that the supplied Age accounts for earlier transit. |

## Reception, delivery and reports

[RFC 9171 §§5.3, 5.4.2, 5.6–5.7, 5.12 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.3) specify the applicable processing sequence and status information.

| Decisions | Implemented behavior and evidence | Limit of the conclusion |
| --- | --- | --- |
| BP5-058, BP5-060 | [Malformed block cases](origination.md#malformed-blocks-and-deletion-reports) check reason 8 and suppression of the private block actions in both orders. | The relay requires a validated primary before reporting. |
| BP5-074 | [Registration order](origination.md#registration-order) compares abandonment and deferral while passive and disconnected. | The agent binds one service to each endpoint. Polling and additional deferral procedures remain outside the profile. |
| BP6-009 | The [codec](../../../../../tests/unit/BundleEncoding_1.test) verifies four-, five- and six-item arrays and rejects three items or malformed extra items. | The sender emits four positions. Extra items exercise syntax only. |
| BP5-017, BP5-018 | `handleAccepted` uses the local registration policy for an exact local service and takes the forwarding branch for a nonlocal destination. | Subsequent forwarding after a local delivery procedure, including per-subject disavowal and exclusion of self, is not represented by these branches. Their conditional behavior is not established by local delivery alone. |
| BP5-047 | Forwarding records are created for nonlocal destinations. Local services apply their registration policy. | Final forwarding failure while still a destination member is not exercised or represented by this local/nonlocal split. Removal of Forward pending while preserving applicable local delivery state remains unproven. |
| BP5-098 | [BundleRequest](../../../../../src/ardora/applications/dtn/BundleRequest.msg) supplies origination fields. The producer interface has no application cancellation request. | The retained-origin cancellation condition is unavailable in this profile. Deletion with reason 3 and the after-release control are not established. |

## Security and TCPCL acknowledgement flags

The [retained BIB comparison](fragment-security-order.md) starts with
a fragmentable original and compares verification inputs before and
after reassembly. BP4-090 and BP6-048 still require production support
for the combined path. The [administrative policy check](operating-policy.md)
also distinguishes a canonical IPN alias from a separate allocation.

**Security and fragmentation.** [RFC 9172 §5.2](https://www.rfc-editor.org/rfc/rfc9172.html#section-5.2)
prohibits adding an integrity or confidentiality block to a bundle already
marked as a fragment. Fragmentation also changes the primary fields that
enter [canonicalization](https://www.rfc-editor.org/rfc/rfc9172.html#section-4).
A retained integrity block alone therefore cannot establish a valid result.
In the fragment fixture the whole-bundle control calls the test verifier
twice. Marked fragments stop before signing or verification. A positive
case requires an applicable processing role and retained security targets
whose integrity can be established at that stage.

**BP6-048.** [RFC 9171 §8](https://www.rfc-editor.org/rfc/rfc9171.html#section-8) requires BPSec support. Per-bundle use is optional. [BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test) and the [context qualification](../../protocol/bpv7/bpsec-context-qualification.md) cover selected whole-bundle BIB and BCB profiles with positive and wrong-key controls. The configured targets, algorithms, peer and roles are bounded. Protected fragments, arbitrary extension targets and general policy combinations are not established. Selected support does not qualify every BPSec target or policy.

**TC5-048.** [RFC 9174 §5.2.3](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.3) says an XFER_ACK sender clears reserved flag bits, but also requires its flags to match the corresponding XFER_SEGMENT including flags the receiver cannot decode. For a received segment with an unknown reserved bit set, those instructions yield different ACK bytes. [`receiveSegment`](../../../../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.cc) constructs the ACK using the complete received `flags` octet, choosing exact echo in this situation. This is an observable implementation choice, not a resolution of the normative conflict. An authoritative clarification is needed before treating either interpretation as satisfying both instructions.

## Which security context fields are observed?

[BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test)
compares each complete emitted bundle with a literal vector. The matching
receiver delivers the single-byte payload once in runs 0, 2 and 4.
The paired runs 1, 3 and 5 keep the same wire image and refuse it at the
receiver. The [RFC 9173](https://www.rfc-editor.org/rfc/rfc9173.html)
parameter checks therefore have a narrower scope than the whole exchange.

* Table 2, §3.3.4, R9173-001 and R9173-003. Both integrity profiles
  explicitly encode unsigned variant 6 and scope 7. The vectors cannot
  establish what a receiver would infer if either parameter were absent.
* Table 5, §4.3.5, R9173-004, R9173-005 and R9173-007. The confidentiality
  profile carries a 12-byte initialization vector, explicit variant 1
  and scope 7. The comparison does not exercise the default variant 3.
* R9173-002 and R9173-006 require a supplied wrapped key. The selected
  profiles use locally configured keys. Neither fixture supplies the
  optional parameter. R9173-008 through R9173-010 identify informative
  examples A.1, A.3 and A.4. The present vectors are different and
  provide no execution evidence for those examples.
