# TCPCLv4 and BP extension qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9-C6](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c6--plan-qualify-optional-tcpclv4-and-bp-compliance-completion)

The sender still holds one bundle. The TCP connection has to carry it in
pieces. If the connection closes halfway through, what can the bundle agent
infer from a successful socket write?

The current [UDP convergence layer](../../../../../src/ardora/applications/dtn/BundleUdpCla.cc)
submits one retained bundle per datagram and applies local contact pacing.
TCPCLv4 needs an independent session and transfer owner over INET's
`TcpSocket`. Keep bundle identity separate from the transfer ID assigned
within one session and direction. TCP delivery does not stand in for the
peer's reported processing of segment data. Keep application delivery
separate from both.

| Qualification | Scope still to implement or prove |
|---|---|
| [RFC 9174 §§4–7](https://www.rfc-editor.org/rfc/rfc9174.html) | The [production campaign](mandatory.md#tcpclv4) exercises contact and session negotiation, directional receive limits, keepalives, transfer extensions, segmentation, cumulative acknowledgments, refusals, session termination and mutual TLS. The [writer comparison](#local-write-boundaries) adds partial submission and termination. Certificate policy and session extension emission remain open. |
| [RFC 9171 §§4.2.7, 4.4.2, 5 and 6](https://www.rfc-editor.org/rfc/rfc9171.html) | Bounded profiles cover [Bundle Age](../../protocol/bpv7/standards.md#bundle-age-profile), [fragmentation and reassembly](../../protocol/bpv7/fragment-reassembly.md), and [delivery reports](../../protocol/bpv7/delivery-status-reports.md). Wider forwarding and retention constraints and other administrative records remain open. |
| [RFC 9758 §§5 and 6](https://www.rfc-editor.org/rfc/rfc9758.html) | Native [routable IPN endpoint support](../../protocol/bpv7/standards.md#ipn-endpoint-profile) covers two wire forms and normalized addressing. |
| [RFC 9172](https://www.rfc-editor.org/rfc/rfc9172.html) and [RFC 9173](https://www.rfc-editor.org/rfc/rfc9173.html) | Treat security blocks, context processing and their interaction with bundle forwarding and CRC in a separate series. |

[NASA HDTN v3.0.0](https://github.com/nasa/HDTN/tree/v3.0.0) is an Apache-2.0
candidate peer for BPv7 and TCPCLv4 checks. The tag resolves to source
commit `7fbe90cdbe3c8c737efaacb5985f881f95fc7d2a`. Its
`bpsink_one_tcpclv4_port4557.json` provides a passive peer and
`bpgen_one_tcpclv4_port4556.json` an active peer. Both configurations
allow a cleartext session and advertise 200,000-byte receive segment
limits. Start with one transfer in each role, compare peer receipt and
terminal application delivery, then force segmentation with a receive
limit below the encoded bundle size. Exercise TLS and reverse traffic
in separate cases.

For an extension-free in-session framing control, split the existing
59-byte BP golden vector after byte 20. Use transfer ID 7, START only on
the first segment and END only on the second. The first header occupies
22 bytes including a zero extension length. The second occupies 18 bytes.
An independent reader should extract two frames from a single 99-byte
callback or from arbitrary partial callbacks. The acknowledgments carry
the corresponding flags, the same ID and cumulative lengths 20 and 59.
The [framing probe](verify_tcpcl_framing.py) matched both ACK byte vectors
and reassembled the frames at all 100 two-chunk splits, including a single
coalesced callback, and for byte-at-a-time input. This is a byte-stream
oracle for the fixed fixture. The production session and independent peer
results below exercise the same framing assumptions through a full connection.

An independent message-body check passed with [NASA JPL Bespoke BPv7
0.5.0](https://github.com/nasa-jpl/bespokebpv7/tree/361a9b17dfbc6f07304601346ff202071ec791af)
at commit `361a9b17dfbc6f07304601346ff202071ec791af`. From an isolated
Python environment with that checkout installed, run
`python -B doc/project/evidence/model/dtn/verify_tcpcl_framing.py --bespoke`.
Both segment bodies and both ACK bodies round-tripped exactly. Its
stream parser expects a separate per-message magic, version and length
wrapper, and returned no frames for the native concatenated RFC message
stream. Use its body classes as an independent byte oracle and qualify an
actual session peer separately.

The optional `--loopback` control carries the fixture over a real local
TCP connection. It exchanges version-4 contact headers, then two
SESS_INIT messages with asymmetric receive limits. A peer segment
limit of 39 B and transfer limit of 59 B admit the 20 B and 39 B
segments. A zero keepalive preference makes the negotiated interval
zero. The receiver decodes the coalesced transfer write using reads of
at most seven bytes. The reverse side checks cumulative ACKs from
single-byte reads. Termination exchanges SESS_TERM and its reply,
followed by EOF in each TCP direction. This qualifies the byte vectors
and stream assumptions using local test endpoints.
[RFC 9174 §§4.2, 4.6–4.7, 5.2 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html).

## Native TCP socket controls

The [native fixture](../../../../../tests/protocol/dtn/Tcpclv4Stream.test)
exchanges the fixed contact, session initialization, 99 B transfer
write, 36 B acknowledgments and termination vectors over INET TCP.
The automatic read case receives the transfer write as one callback.
The explicit read case limits callbacks to seven bytes and reconstructs
both segments. Both cases passed in debug and release. This qualifies
socket behavior for the production convergence-layer session owner.

The native fixture uses `Tcpclv4StreamFramer` to locate contact and
message boundaries before comparing the independent wire vectors.
The framer handles incomplete and coalesced callbacks, and refuses
oversized segment and extension lengths as soon as their length
fields are available. The production convergence layer builds negotiation,
cumulative transfer state and bundle-agent integration on those boundaries.

## Pinned HDTN peer

The cleartext active probe now connects to the pinned HDTN
`bpsink-async` over loopback. Its modified passive configuration
uses an ephemeral port and an advertised receive segment limit of
32 B. The source and sink advertise `ipn:10.0` and `ipn:11.0`.
The 82 B BPv7 bundle crosses in segments of 32, 32 and 18 B.
The peer acknowledges cumulative lengths 32, 64 and 82, replies
to session termination and reports one 32 B ADU with zero duplicates.
The session is reproducible with `verify_tcpcl_framing.py --hdtn-sink PORT`.
Build and run logs are under `/tmp/inet-hdtn-peer-build.pZ0PSN`.

The reverse probe accepts an active HDTN `bpgen-async` connection
and advertises a 32 B receive segment limit. It validates HDTN's
critical Transfer Length extension, the 99 B declared length,
the four segments of 32, 32, 32 and 3 B, and the decoded BPv7 endpoints
and 32 B payload. HDTN reports one acknowledged bundle and no
reconnects. The passive probe uses `--hdtn-source PORT` and the
isolated Python environment with `cbor2`. These exercises use
test endpoints over localhost.

### TLS 1.3 passive peer probe

The pinned HDTN sink advertised CAN_TLS and negotiated TLS 1.3 on
loopback. The active Python probe verified the sink certificate for
`127.0.0.1`, exchanged SESS_INIT over TLS, transferred the 82 B bundle
in the same three segments, and completed SESS_TERM over TLS.
The sink did not send a TLS CertificateRequest even though the active
probe had a client certificate available. RFC 9174 §4.4.3 requires the
passive entity to request it. This peer run verifies the upgrade and
protected framing with server authentication. Mutual authentication and
certificate-to-bundle-node binding require a separate peer fixture.
[RFC 9174 §§4.4.2–4.4.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.2).

To reproduce, use the passive configuration above with `tlsIsRequired`
enabled and `certificatePemFile` and `privateKeyPemFile` set to the
test server credentials. Issue the server certificate with an IP SAN
for `127.0.0.1` and use the issuer as `CA.pem` below. Supply separate
test client credentials.

```sh
python3 verify_tcpcl_framing.py --hdtn-sink PORT \
    --hdtn-sink-tls CA.pem client.pem client.key
```

## Production session and HDTN interoperation

`BundleTcpCla` runs over INET TCP with explicit bounded reads. It
binds the session to a configured peer, negotiates directional receive
limits, and uses one in-flight segment per outbound transfer. It sends
the Transfer Length extension for segmented sends and checks any
received declaration against the actual transfer. The receiver
acknowledges the final segment only after the bundle agent commits
admission. Duplicate, full and invalid admissions return distinct
refusals. The session ends through a TCPCL termination exchange or
an absolute timeout. [RFC 9174 §§4.2, 4.6–4.7, 5.2 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html).

The [native fixture](../../../../../tests/protocol/dtn/BundleTcpSession.test)
covers a single segment, a four-segment transfer, bundle store refusal,
peer ID mismatch, connection timeout, transfer MRU refusal before
submission, and bundle expiry before the contact. With keepalives
enabled, the smaller advertised interval sets the send timer and
twice that interval sets the receive idle timeout. Zero from either
peer disables both. The native fixture checks both negotiations and
idle termination on a long-delay link. The existing absolute session
timeout still bounds the session. The cleartext cases also verify FIN
after a lower-version response, refusal of live parameter changes,
refusal ordering for pipelined transfers and a late bundle queued during
termination.
An active session sends one whole bundle by default. A configured
higher transfer limit lets it send additional retained bundles to
the same peer in order, with a new Transfer ID for each attempt.
A refused bundle uses one attempt and is skipped for the rest of the
session. The native fixture checks two acknowledgments in one
session and the case where the receiver's full tombstone store
refuses one of the two bundles.
The optional fragment profile carries one pre-existing BPv7 fragment
per TCPCL transfer and shares the agent's admission outcomes with UDP.
The final acknowledgment follows fragment admission.
[Fragment evidence](../../protocol/bpv7/fragment-reassembly.md#tcp-convergence-layer).
An active endpoint can retry a refused TCP open by setting
`maxConnectRetries` above its default of zero. It waits one second after
the first failure and doubles the delay up to 60 seconds. This policy
ends on TCP establishment. Authentication failure or a dropped session
does not start a new connection. See the [refusal and recovery checks](../../../../../tests/protocol/dtn/bundle-report-defaults.md).
General contact routing and
bidirectional transfer scheduling remain outside the verified profile.
[RFC 9174 §§4.7, 5.1.1 and 5.2.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-5).

## Native mutually authenticated TLS

Build ARDORA with TLS support and matching INET and OMNeT++ libraries
before running the native TLS driver. The ARDORA build enables TLS and
links OpenSSL. Both peers can require TLS 1.3, which they advertise in
the contact header before the upgrade. A peer
that declines TLS cannot reach SESS_INIT or transfer a bundle.
Apply `requireTls = true` together with the CA, certificate chain and
private key paths on each convergence layer. The passive role requests a
certificate and verifies it just as the active role verifies the passive
certificate. The PKIX chain and role are checked by OpenSSL. The
`id-on-bundleEID` subject alternative name must contain a supported BP
node ID. Its normalized form must match the configured peer node, and
the ensuing SESS_INIT must advertise that same node. For example,
`IPN:0.11.0` and `ipn:11.0` identify the same node under the default
allocator.
If EKU is present, this policy also requires `id-kp-bundleSecurity`.
The session uses INET TCP for encrypted records and leaves certificate
time validation and random generation to OpenSSL on the host. This
profile does not perform OCSP or DNS/IP certificate authentication.
[RFC 9174 §§4.3–4.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.3).

The [verification driver](verify_tcpcl_tls.py) creates temporary credentials
and exercises the production native modules in both roles. Debug and
release each passed eight cases. The successful four-segment transfer
delivered one bundle under mutual TLS and completed SESS_TERM. The
other cases rejected a wrong server NODE-ID, wrong client NODE-ID,
untrusted issuer, unsuitable EKU, either direction of TLS downgrade,
and a SESS_INIT node that differed from the authenticated peer.

Run the controls from the ARDORA checkout with matching libraries.

```sh
for mode in debug release; do
    .agents/skills/ardora-simulation/scripts/with-ardora python3 \
        doc/project/evidence/model/dtn/verify_tcpcl_tls.py --mode "$mode" || exit 1
done
```

### Independent TCPCLv4 wire peer

The [external peer driver](verify_tcpcl_tls_peer.py) uses Python's TLS
socket API, an independent TCPCL encoder and decoder, and an independently
encoded BPv7 bundle carrying 32 application bytes. A [loopback bridge](tcpcl-tls-relay.test)
copies bytes between an OS TCP socket and the simulated INET TCP socket.
The bridge does not interpret contact headers, TLS records, or bundles.
The Python peer validates the CA chain during the handshake and reads the
certificate's BundleEID SAN independently from the TCPCL node ID.

The independent driver runs 33 cases per role and two active reconnect cases per build. The
matched certificate case and the case with an equivalent explicit-allocator
IPN identity each complete a three-segment transfer over mutual TLS
1.3, followed by SESS_TERM and TLS closure alerts. Both roles reject a
trusted certificate for another BP node and a certificate whose sole
BundleEID entry is an HTTPS URI. A leaf with the same HTTPS entry
followed by a valid IPN node ID completes the transfer in both roles. Both roles
also terminate with Contact Failure when the trusted peer advertises a
different or empty SESS_INIT node ID. When the peer declines TLS, the first
message after contact is plaintext SESS_TERM Contact Failure
(`05 00 04`). The driver checks production session counters, transport
closure in each negative case, and the delivered application bytes in the
passive positive cases.
[RFC 9174 §§4.4.3–4.4.4 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.3).

The two restart cases stop the active adapter at 1.2 s, restart it at
1.5 s and reconnect to the original address. The bundle agent still
owns the same 76-byte bundle. The independent peer verifies the bytes
and each acknowledgment boundary. At a 32-byte maximum the segments
are 32, 32 and 12 bytes. A new 16-byte maximum produces four 16-byte
segments and a 12-byte tail. Both transfers start with ID zero. A
different trusted identity on the second connection instead yields
`bad_certificate`, one successful session and one failure. These
observations cover adapter restart, without asserting automatic
reconnection after an established session fails.

### Certificate path and subject controls

In cases 44–63 the peer first checks each chain with OpenSSL for its
intended role, then presents it to the simulated endpoint. Both roles
accept an authorized issuer and reject a non-CA or an issuer lacking
certificate-signing usage. One extra intermediate is accepted with a
path limit of one and rejected at zero. A permitted DNS name succeeds
and an excluded one fails while the BundleEID stays fixed. An unknown
extension changes from accepted to rejected when marked critical. A
future validity start also causes rejection. Each rejected chain yields
`bad_certificate` and TCP closure before session establishment.

Cases 64–67 use a critical matching subject alternative name (SAN) with
an empty Subject or an organization-only Subject without a Common Name.
Both roles complete the bundle transfer in both cases. This covers
[RFC 9174 §4.4.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.2)
for these forms under the [RFC 5280 SAN rule](https://www.rfc-editor.org/rfc/rfc5280.html#section-4.2.1.6).
The DNS controls exercise DNS subtrees only. The local trust anchor and
selected chains leave other PKIX policies open.

The first certificate-policy run showed that a leaf restricted to key
agreement could reach SESS_INIT. With the new signature usage check it
fails during TLS in both roles. The callback also maps policy and path
failures to the alert required by RFC 9174 §4.4.4.1. Previously the peer
observed different alerts for a missing issuer, expiry and a wrong node.
The [control matrix](mandatory.md#paired-tls-evidence) records the limits.

The paired run uses Python 3.14 with `cryptography`, OpenSSL 3.5.5 and
compatible ARDORA and INET libraries. The driver uses Python's
`get_unverified_chain` and the OpenSSL `x509` validity-date options.
It generates temporary test credentials and builds the loopback fixture
for the selected build mode.

```sh
.agents/skills/ardora-simulation/scripts/with-ardora uv run --with cryptography python3 doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py --mode debug
.agents/skills/ardora-simulation/scripts/with-ardora uv run --with cryptography python3 doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py --mode release
```

### Certificate version and negotiated parameters

[RFC 9174 §4.4.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.2)
requires version 3 end certificates. In [peer cases](verify_tcpcl_tls_peer.py)
68–74 ARDORA opens the session. In 75–81 it listens. Each sequence starts
with a successful v3 exchange. The test authority signs v1 and v2 leaves
for the same key and subject. OpenSSL checks their version and verifies
each path for the intended role before the connection. Each legacy leaf
elicits `bad_certificate` before SESS_INIT. The leaf callback checks the
version explicitly. Both older formats also lack the required BundleEID
extension, so the alert cannot distinguish those two checks.

For v3, the peer next presents the bundleSecurity extended key usage with
the correct TLS role and then with the opposite role. Only the matching
role completes a session. The last two exchanges constrain the peer to
P-256 and X25519 in turn. The driver reads the selected group from the
final ServerHello and checks the session version and suite against the
TLS 1.3 choices in [RFC 8446 §9.1](https://www.rfc-editor.org/rfc/rfc8446.html#section-9.1),
as referenced by [RFC 9325 §4.3](https://www.rfc-editor.org/rfc/rfc9325.html#section-4.3).
Both roles negotiated TLS 1.3 with `TLS_AES_256_GCM_SHA384` in the
measured environment. The default group was 0x11ec and the constrained
groups were 0x0017 and 0x001d. These observations cover three negotiated
combinations. Other library defaults and the remaining certificate policy
rules still need review.

### Native cleartext interoperability with HDTN

The [reproducible active comparison](hdtn-qualification.md)
uses a 76-byte bundle, five segment limits and two local write policies
over cleartext and server-authenticated TLS 1.3.
An additional run checks a service mismatch after TCPCL acknowledgment.
The earlier exchanges below used a different bundle and included the
passive role.

The production module also exchanged bundles with the pinned HDTN
build in both roles. A byte relay connected a native INET TCP socket
to a local OS TCP socket. It forwarded the stream without parsing
TCPCL or BP. As active peer, INET sent 82 bundle bytes in 32, 32 and
18 byte segments. HDTN reported one 32-byte ADU and zero duplicates.
As passive peer, INET received HDTN's 99-byte bundle in 32, 32, 32
and 3 byte segments, validated the sender's Transfer Length
extension and delivered a single 32-byte ADU. HDTN reported one
acknowledged bundle and zero reconnects. Both INET sessions recorded
one completed termination exchange and zero failures.

The rerun after adding delivery reports retained the same active
result. HDTN's wall-clock generator emitted two bundles in the
passive run. The relay harness reconciled both application deliveries,
eight received segments, and HDTN's two acknowledged bundles.

The passive direction also exercises the CRC-32C Hop Count block in
HDTN's bundle. The local profile accepts a single validated block
within its hop limit for a configured destination service. Native
relay fixtures check rewriting over UDP and across two TCPCLv4
sessions. The TCPCLv4 case checks the full incremented wire, final
acknowledgment, and delivery at the limit.
[Static forwarding evidence](../../protocol/bpv7/standards.md#hop-count-forwarding-profile) · [TCPCL relay fixture](../../../../../tests/protocol/dtn/bundle-tcp-hop-count.md) · [RFC 9171 §4.4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3).

The local run directory is
`/opt/workspace-opt/inet-maritime-tcpcl.n4bXuC`. It contains the
`hdtn-relay.test` source, `run-interop.sh`, the peer logs and the
active/passive scalars. The HDTN build is the pinned peer above.

## Local write boundaries

A peer can read only the first 20 bytes even when TCP already holds
the entire message. [BundleTcpPartialWrite](../../../../../tests/protocol/dtn/BundleTcpPartialWrite.test)
therefore observes the local socket submissions and independently
compares the byte stream at a listening peer. The trace requires a
refusal to reach the sender before the final submission while the
bundle agent still holds the subject for forwarding and transmission.

| Runs | Observation |
|---|---|
| 0, 13 | The paced sender splits 59 payload bytes into 24, 24 and 11. The unpaced control submits a whole segment at once. |
| 1, 14, 15 | The refusal arrives after 20 or 58 of 59 message bytes, or after 20 of 81 for a single START and END segment. The peer receives the tail and no further segment of that transfer. |
| 2–4 | Peer termination, residence expiry at 1.070 s and idle timeout yield exact prefixes of 20, 40 and 20 bytes followed by TCP closure. The pending END flag does not complete the transfer. |
| 5–8 | With a local offer of three seconds and a floor of two, offers of one and zero seconds fail with Contact Failure. Two and three establish a session. |
| 9 | SESS_INIT encodes zero node length followed immediately by the four zero extension-length octets. |
| 10–11 | Starting at the final or penultimate transfer ID reaches the last acknowledgement with a further subject waiting. The next message terminates for Resource Exhaustion. |
| 12 | A crossed KEEPALIVE when disabled elicits a rejection only after the segment tail. |

The [independent TLS peer](verify_tcpcl_tls_peer.py) checks the reassembled
bundle and cumulative acknowledgements with 11-byte local writes spaced
1 ms apart in run 82. Runs 83–85 and 86–88 exercise the active and
passive roles respectively. Each trio checks AES-128-GCM, ChaCha20-Poly1305
and the version mismatch against a TLS-1.2-only peer. The suite overrides
apply only to the simulation child process. The [policy review](tls-policy-review.md)
records the remaining certificate and library checks.
