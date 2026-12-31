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
| BP4-003 | `appendHead` uses preferred unsigned widths. The outer bundle array is indefinite and produced block arrays and byte strings are definite. [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) includes independent golden output and width controls. | The fixture does not compare every supported block and administrative field at every width transition. Legal indefinite inner block arrays are structurally checked but refused as outside this profile. Indefinite payload byte strings are malformed. |
| BP4-019, BP4-021, BP4-109, BP4-117 | Production `appendCrc` emits CRC-32C. Independent X-25 CRC-16 vectors with asymmetric values are accepted on whole data bundle primary and payload blocks. Corrupt controls are rejected. The CRC calculation keeps the byte-string head and zeroes the value bytes, consistent with verified [erratum 8043](https://www.rfc-editor.org/errata/eid8043). | There is no selectable CRC-16 production encoder for the requested whole-bundle checks. These receive vectors do not establish CRC-16 output, including output byte order, or checksum coverage for an accepted indefinite inner block. |
| BP4-077 | Endpoint normalization accepts configured `dtn` and `ipn` identities. [BundleIpnEndpointMatching](../../../../../tests/protocol/dtn/BundleIpnEndpointMatching.test) tests three distinct node identifiers and equivalent wire forms. | Unique assignment across nodes is a deployment property. The test does not check two nodes configured with the same or equivalent administrative identifier. |
| BP4-090 | `appendPrimaryBlock` selects eight base fields plus two fragment fields and a CRC field when present. [BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test) checks a CRC-free eight-field primary protected by a primary-targeted BIB. | That security origination profile protects whole bundles. It does not emit a primary-protected fragment with the ten-field CRC-free primary. |
| BP4-052 | RFC 9171 §9.6 records `dtn` and `ipn`. Section 4.2.5.1.1 defines the `dtn` scheme. [RFC 9758 §§5–6](https://www.rfc-editor.org/rfc/rfc9758.html#section-5) updates `ipn` representation and interpretation. The [registry and endpoint review](origination.md#matching-endpoint-identities) links the corresponding IANA entries. | This is a specification and registry check for the two supported schemes. The implementation accepts bounded subsets of both schemes. |

## Age, hop count and forwarding

[RFC 9171 §§4.4.2–4.4.3 and 5.4–5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.2) distinguish sender clock accuracy, reception or creation time, and the final handoff to a convergence layer.

| Decisions | Implemented behavior and evidence | Limit of the conclusion |
| --- | --- | --- |
| BP4E-014, BP4E-016 | The decoder requires an Age block for zero creation time and rejects duplicates. [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) 34–36 compares zero, two and one block on received zero-time bundles. `handleRequest` creates a bundle with the agent's positive simulation-clock time. | The originator has no inaccurate-clock mode or local Age construction, so zero-time production and duplicate-free construction through repeated forwarding remain untested. |
| BP4E-018 | The decoder checks Hop Count limit 1–255 and [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) exercises both endpoints and invalid values. The configured `forwardHopCount` profile advances a received block. | There is no configured Hop Count originator whose selection of 0, 1, 255 and 256 can be exercised. |
| BP5-025 | [BundleContacts](../../../../../tests/protocol/dtn/BundleContacts.test) 0–13 exercises configured UDP contact and peer routing. Other convergence adapters are available separately. | This does not demonstrate selection between two eligible adapters for the same selected next hop, the reversed eligibility case, or the contraindicated outcome when neither is suitable. |
| BP5-026 | Production TCPCLv4 exists. The [TCPCL qualification](tcpclv4-qualification.md) records independent HDTN exchanges, including a 32-byte ADU delivery, and independent wire-peer checks. | Those exchanges do not establish every applicable RFC 9174 wire, session and lifecycle requirement. TCPCL over TCP remains a partial qualification, not an unrestricted interoperability claim. |
| BP5-033 | The forwarding preparation path rewrites an existing Age using elapsed time since admission. [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) 5–10 tests received bundles and exact elapsed residence. | The originator does not construct an Age block, so elapsed time from local creation with an originated Age block is not exercised. |
| BP5-038 | `recordTcpForwarding` produces a requested forwarding report after successful forwarding, and [BundleTcpReconnect](../../../../../tests/protocol/dtn/BundleTcpReconnect.test) checks reason zero on acknowledgement. | A terminal unsuccessful CLA outcome without retry and its possible forwarding report are not observed. The successful case cannot establish the reason for that outcome. |
| BP5-051 | The receive path uses an Age block when creation time is zero. [BundleTrafficPared](../../../../../tests/protocol/dtn/BundleTrafficPared.test) 9–14 tests the lifetime boundary. For nonzero creation time it uses the configured accurate clock. | Source-specific clock accuracy is not modeled. A nonzero timestamp from a source known to have an inaccurate clock cannot select Age over timestamp subtraction. |

## Reception, delivery and reports

[RFC 9171 §§5.3, 5.4.2, 5.6–5.7, 5.12 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.3) specify the applicable processing sequence and status information.

| Decisions | Implemented behavior and evidence | Limit of the conclusion |
| --- | --- | --- |
| BP5-058, BP5-060 | `decodeReceived` validates before the agent applies unsupported-block actions. The agent's explicit reason-8 report branch is for `BAD_CRC` with an identifiable primary. Malformed inputs are otherwise refused. The [origination review](origination.md#open-processing-requirements) distinguishes these paths. | A structurally malformed canonical block with valid primary has no demonstrated reason-8 deletion report. Nor has a later reporting, removable or deleting block been independently observed after an earlier malformed block to establish suppression of each later action. |
| BP5-074 | `handleAccepted` delivers to an active connected service and otherwise retains the bundle for later activation or expiry. [BundleAgent_1](../../../../../tests/module/BundleAgent_1.test) 0–4 exercises available and deferred delivery. | Per-registration abandonment and a choice between abandonment and deferral are not implemented in this path. The available behavior is deferral. |
| BP6-009 | `encodeStatusReport` emits four ordered status items. The decoder loops over four and requires the information array to end there. [BundleDeliveryReport](../../../../../tests/protocol/dtn/BundleDeliveryReport.test) checks four-item output and a short control. | RFC 9171 §6.1.1 permits four or more items. A status record with an additional registered item is outside the current decoder profile, so extensible status information is not qualified. |
| BP5-017, BP5-018 | `handleAccepted` takes the local delivery or deferral branch for an exact local service and takes the forwarding branch for a nonlocal destination. | Subsequent forwarding after a local delivery procedure, including per-subject disavowal and exclusion of self, is not represented by these branches. Their conditional behavior is not established by local delivery alone. |
| BP5-047 | Forwarding records are created for nonlocal destinations. Local services use delivery or deferral instead. | Final forwarding failure while still a destination member is not exercised or represented by this local/nonlocal split. Removal of Forward pending while preserving applicable local delivery state remains unproven. |
| BP5-098 | [BundleRequest](../../../../../src/ardora/applications/dtn/BundleRequest.msg) supplies origination fields. The producer interface has no application cancellation request. | The retained-origin cancellation condition is unavailable in this profile. Deletion with reason 3 and the after-release control are not established. |

## Security and TCPCL acknowledgement flags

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
