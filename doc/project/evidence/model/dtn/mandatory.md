# Mandatory BPv7 and TCPCLv4 checks

The [observation ledger](../../../audit/campaign/observations.csv) identifies the fixture and run range for each decision. Both builds use OMNeT++ 6.5.0 and INET 4.8.0.

## BPv7 and RFC 9758

The initial paired native campaign provided scoped evidence for 59 of 69 mandatory conditional decisions. Forty-seven had verified observations and 12 had partial evidence, leaving ten without an observation at that stage. All 15 distinct fixtures ran successfully in release and debug, for 224 selected scenarios per mode.

- Independent vectors exercise the DTN and IPN endpoint forms, RFC 9758's unsigned components, the three standard extension types, and Hop Count shape and width. A relay advances Age and Hop Count while replacing or stripping Previous Node. The origin suppresses Previous Node with attachment configured.
- The delivery and contact experiments distinguish a registered local consumer, unavailable consumer, incomplete fragment coverage, successful handoff and a declared forwarding failure. The no-timely-contact fixture separates expiry from earlier deletion for reasons 6 and 7, and checks that deleting one subject preserves the other.
- The damaged-block and private-extension controls check exact reason 8 and 11 reports, rejection and removal. The [malformed-block comparison](origination.md#malformed-blocks-and-deletion-reports) also verifies reason 8 when the primary is intact.
- Complete return-contact vectors check administrative record structure, fragment offsets and lengths, and the UDP pacing interval. The TCP residence probe checks the named forwarding constraint around a successful final acknowledgement and the forwarding and segmentation constraints at expiry. The [adapter comparison](profile-review.md#age-hop-count-and-forwarding) observes reason zero after a full acknowledgement and after a final refusal without retry. The protected receive experiment proves selected integrity verification.

The [origination and endpoint checks](origination.md) extend the initial review to three fixed BPSec profiles, equivalent IPN representations and all four modeled status report defaults. The default controls establish the behavior of the agent. BP5-006 still requires a deployment assessment of the traffic risk when reports are enabled.

The [clock and registration cases](origination.md#local-clock-accuracy) cover BP5-051 and BP5-074. The uncertain receiver requires Age even for nonzero timestamps. The service chooses abandonment or deferral independently for each registered endpoint.

## Remaining decisions

- The [endpoint review](profile-review.md#wire-format-and-endpoint-identity) identifies the registered specifications for the two supported schemes. BP4-052 covers the registry references for these two schemes. For BP4-077, three distinct configured administrative EIDs reached their intended nodes. A deployment must still ensure unique allocation.
- The [lifecycle checks](lifecycle.md) observe Dispatch pending at creation and the transition to Forward pending (BP5-012, BP5-020 and BP5-021). They also observe pending reception before decoding (BP5-055), the byte-zero carrier (BP5-092) and release of the modeled holds (BP5-096). BP5-017 and BP5-018 need a post-local-delivery forwarding path that can detect loss of membership and exclusion of self.
- BP5-047 needs a failure that occurs while the agent remains a member of the destination. The [BP5-098 comparison](operating-policy.md#canceling-a-queued-transmission-bp5-098) covers cancellation before submission. A retained copy after commitment remains open.
- The bounded adapter and report comparisons leave wider TCPCL interoperability and BPSec capabilities open.

## TCPCLv4

The active endpoint sends its contact header at TCP establishment. The passive endpoint waits for the active header, and the endpoints negotiate before bundle transmission. Refused or silent TCP opens retry with the configured delay and without overlap. Missing and malformed headers, an unknown message and a disabled KEEPALIVE each have a separate control.

[BundleTcpSession](../../../../../tests/protocol/dtn/BundleTcpSession.test) exercises 56 cases. The active role receives a lower-version contact prefix in run 50. Both builds initially reset TCP. After the closure correction, both sent FIN without SESS_INIT or SESS_TERM. Run 30 separately observes the passive role's v4 contact header and immediate SESS_TERM Version mismatch, followed by FIN after the peer reply. Runs 24 and 51 set all seven reserved contact bits with CAN_TLS clear in each receiving role.

Run 51 proposes a smaller Segment MRU on an established session. Message Unexpected is followed by the remaining segment at the original negotiated limit. This exercises the live change restriction in TC4-126. The independent peer reduces the limit on a subsequent connection, as described below. The [writer cases](tcpclv4-qualification.md#local-write-boundaries) separately vary the advertised node ID and the minimum acceptable keepalive.

The transfer cases differentiate whole-bundle and segmented transfers, early refusal, and acceptance of a later queued transfer. Run 52 pipelines two complete transfers and requires the first transfer's ACK before refusal of the second. Run 49 queues an eligible outbound bundle after the original SESS_TERM and checks that no START appears before TCP closes. It also checks refusal of a new inbound START and its continuation during Ending.

[TcpclMandatoryWireFlags](../../../../../tests/protocol/dtn/TcpclMandatoryWireFlags.test) passed all four runs in each mode. Two runs check outbound segmentation with one literal Transfer Length item and verify that reserved ACK bits leave transfer progress unchanged. Two runs send a two-segment bundle without a Transfer Length item, check exact application delivery, and compare the results with reserved session item, segment and termination flags clear or set. Reserved segment bits are copied in the ACK. Other controls distinguish matching, short, long and duplicate Transfer Length items, and optional and critical unknown items with the same reserved flags set.

The default connection submits each segment in one TCP request. In
[BundleTcpPartialWrite](../../../../../tests/protocol/dtn/BundleTcpPartialWrite.test),
the peer refuses the transfer while the sender still holds part of the
segment. Even with one byte left, the sender completes that segment and
starts no further segment for the refused transfer (TC5-065 and TC5-066).
Termination during a partial write instead closes TCP at the observed
prefix without inserting SESS_TERM (TC5-103 and TC5-104).

### Failure during a duplex transfer

In run 53, the independent peer withholds the acknowledgement for the
first 32 bytes of transfer 0. It opens transfer 7 in the reverse direction
and waits for the acknowledgement of its first byte before resetting TCP.
The old adapter discarded both transfers without telling the bundle
protocol agent (BPA). The BPA now emits one transmission failure for 0
and one reception failure for 7, with the adapter as signal details.
Direction matters because each sender chooses its own IDs.

Run 54 lets the outgoing transfer complete, then sends a new START while
the adapter is ending the session. Refusing that new transfer must preserve
the failure indication for 7. In run 55 the peer closes after a single
byte of a two-byte first segment. The identifier is already available
even though the complete segment cannot be parsed. The test checks both
failure indications and the absence of stale forwarding or segmentation
holds on the retained copy. A prefix shorter than the transfer ID provides
no such identifier. Run 51 supplies a successful control.

See the [lifecycle measurements](lifecycle.md) for the distinction
between a retained copy and a pending transfer.

## Paired TLS evidence

The campaign replays eight controls with the [two-node driver](verify_tcpcl_tls.py) and 117 with the [independent peer driver](verify_tcpcl_tls_peer.py) in each build mode. The shared observations cover the TLS-enabled ARDORA builds. The peer driver compiles a relay and uses Python `cryptography` and runtime test credentials.

| Decisions | Observed result and boundary |
|---|---|
| TC4-039, TC4-051 | The independent peer requires exact `dtn! 04 01` contact bytes in both TLS-configured roles. When that peer advertises CAN_TLS clear, both production roles return plaintext `05 00 04`, accept `05 01 04` and close simulated TCP without further data. |
| TC4-058, TC4-079, TC4-080, TC4-087 | With CAN_TLS set on both sides, the independent peer negotiates TLS 1.3 immediately after the contact headers. The active role initiates an encrypted SESS_INIT with the expected node and MRUs. The matched transfer and SESS_TERM exchange ends with TLS close alerts on that connection. Restarting the active adapter establishes fresh TLS. Replacing the server certificate with a different node prevents a second session. The broader BCP 195 parameter matrix remains open. |
| TC4-061, TC4-062 | A trusted certificate with only an HTTPS URI in its BundleEID SAN fails in each role. Both roles complete the transfer when that same URI precedes a matching IPN node in a second BundleEID entry. An uppercase, three-component IPN SAN with explicit default allocator zero matches the corresponding two-component TCPCL node ID and completes the transfer in both roles. TCPCL uses the same endpoint normalization for the certificate identity and the node advertised in SESS_INIT. |
| TC4-063, TC4-070, TC4-078 | The two roles present v3 leaves with the expected BundleEID SAN. The independent peer checks its OID and exact ASN.1 IA5String encoding. Both reject a missing name, a UTF8String carrying the correct address, a malformed URI and a service endpoint. The fixture does not test the full PKIX constraint set or a CA policy that prohibits NODE-ID. |
| TC4-083, TC4-085, TC4-086 | The independent TLS peer requires a certificate signed by its configured CA. Both roles present leaves with the expected BundleEID, and the passive role rejects an otherwise trusted client certificate with a different NODE-ID. The peer checks the presented leaf and issuing intermediate in order against a root-only trust store. |
| TC4-088, TC4-090, TC4-092, TC4-093 | The loopback peer tests a certificate for a different BP node in both roles and independently observes production TCP closure. The two-node controls also reject an untrusted server and a server certificate missing the configured extended purpose. The independent peer requires `bad_certificate` in both roles for an omitted intermediate, expired leaf, invalid signature, invalid KeyUsage or missing bundleSecurity purpose. Omitting both usage extensions succeeds. |
| TC4-098, TC4-099 | A trusted, correctly named TLS handshake with a conflicting SESS_INIT node ID produces encrypted `05 00 04` and closure in both production roles. Omitting the node ID yields the same protected failure. |
| TC7-012 | Both production roles complete a mutually authenticated TLS 1.3 bundle exchange with an independent peer. |

See the [qualification report](tcpclv4-qualification.md#independent-tcpclv4-wire-peer) for reproduction commands and the distinction between certificate and session identity.

## Which TLS checks remain open?

The [certificate comparisons](tcpclv4-qualification.md#certificate-path-and-subject-controls)
verify both subject forms in TC4-067. TC4-063 remains partial pending a
review of the remaining applicable PKIX rules and updates for this trust
policy. The [version and purpose controls](tcpclv4-qualification.md#certificate-version-and-negotiated-parameters)
verify TC4-066 for both roles and add role-specific usage checks to TC4-063.

For TC4-080 the [RFC Editor’s BCP 195 index](https://www.rfc-editor.org/info/bcp195/)
lists RFCs 8996, 9325 and 9852. [RFC 9325](https://www.rfc-editor.org/rfc/rfc9325.html)
replaces the RFC 7525 text cited in RFC 9174. [RFC 9852](https://www.rfc-editor.org/rfc/rfc9852.html)
addresses new protocols. Here the endpoint sets TLS 1.3 as its minimum
and the peer checks the negotiated version, suite and group. Compare the
remaining enabled combinations with the effective library policy before
closing TC4-080.

The [TLS policy review](tls-policy-review.md) distinguishes default
settings from forced TLS 1.3 suite choices. Both roles also reject a
TLS-1.2-only peer that advertised TLS support. TC4-063 and TC4-080
remain partial. Cases 89–106 compare directory constraints, an
explicit issuer policy, signed offline revocation lists and RSA
credentials in both roles. Cases 107–116 check expired and future
revocation lists, a signer lacking the required key usage and repeated
default-policy handshakes in fresh processes.

The [allocation and capacity comparison](operating-policy.md) shows why
an administrative IPN alias needs an inventory check and why submission
time and delivered frame time differ. The [fragment security comparison](fragment-security-order.md)
checks the retained results after reconstruction in the test. The
production codec still refuses those fragments.

An omitted local ID has length zero (TC4-114). A negotiated keepalive
below the configured floor produces Contact Failure (TC4-125). A sender
that uses the last available ID terminates for Resource Exhaustion
(TC5-024). Accepting an unexpected peer ID (TC4-122) and originating
session extensions (TC4-127 and TC4-129) remain conditional.
