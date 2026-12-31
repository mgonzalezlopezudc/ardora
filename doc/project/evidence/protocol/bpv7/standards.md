# Selected BPv7 wire encoding

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9 plan](../../../../../plan/pending/u9-delay-tolerant-networking.md)

The U9-C1 codec implements a restricted wire profile for INET research. The following table distinguishes implemented wire behavior from requirements for a complete bundle protocol agent.

| Requirement | Profile behavior and evidence |
|---|---|
| [RFC 9171 §4.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.1) | Mandatory indefinite outer array, primary first, exactly one payload last, unique block numbers and shortest unsigned integers and definite lengths. The decoder consumes the entire input. Inner indefinite arrays in the selected grammar are structurally checked and refused as outside the profile. |
| [§§4.2.1–4.2.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.1), [§§4.3.1–4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1) | The codec defaults to CRC-32C and supports X-25 CRC-16 in both directions on the primary and payload blocks of plain whole data bundles. Both wire CRCs use network byte order. The calculation keeps the CBOR byte-string head and zeroes only the value bytes, as clarified by [verified erratum 8043](https://errata.rfc-editor.org/id/8043). |
| [§§4.2.3–4.2.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.3) | Local encoding emits the must-not-fragment bundle flag and zero payload flags. Decoding ignores unrecognized flags for decisions and returns their raw values as metadata. Bundle bit 21 and block bit 7 are unassigned in the [IANA registries](https://www.iana.org/assignments/bundle/bundle.xhtml). Administrative records requesting a reception report receive a malformed disposition. Application acknowledgement requests are recognized and refused by policy. |
| [§4.2.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.5) | Bounded lowercase ASCII `dtn://node/` source and `dtn://node/service` destination coexist with numeric routable `ipn` endpoints. The report-to address is Null. See the [IPN endpoint profile](#ipn-endpoint-profile). |
| [§§4.2.6–4.2.7](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.6), [§5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.5) | The default receiver compares a nonzero timestamp with local DTN time. Zero creation time or an uncertain local clock selects Bundle Age. Age equal to lifetime remains eligible. A later age expires. |
| [§§4.2.8 and 4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.2) | The opaque ADU uses an untagged definite-length byte string. An indefinite payload string is malformed under §4.3.2. The parser distinguishes a CBOR tag 24 wrapper outside the selected profile from the selected plain encoding. [Reported erratum 8645](https://errata.rfc-editor.org/id/8645) discusses the relationship between the block bytes and their content. |
| [§4.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4) | The bounded profile advances a CRC-32C Bundle Age block at convergence-layer handoff. Opt-in static forwarding advances Hop Count. Static forwarding removes an incoming Previous Node block and may attach the current relay's ID. On reception of ordinary whole data bundles, the reader validates canonical fields and CRCs before applying [§5.6 step 4](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.6). An unknown block is retained, removed or causes deletion with reason 11. Deletion takes precedence over removal. The agent can return a requested deletion report. An enabled relay can also report reception of an unprocessable block that requests this action. |
| [§§5–8](https://www.rfc-editor.org/rfc/rfc9171.html#section-5) | Registration, forwarding and retention require later work. Full BPv7 processing, fragmentation, BPSec, interoperability and administrative records remain outside C1. [RFC 9713](https://www.rfc-editor.org/rfc/rfc9713.html) updates administrative record registry usage. Verified errata 8525 and 7337 address status reports and Appendix B presentation. |

## Status report generation

Reports are disabled by default. The [opt-in simulation](../../model/dtn/origination.md#reserved-return-capacity)
reserves one return opportunity per report at 100 ms intervals on a
dedicated UDP path. BP5-006 still requires a deployment assessment of
the risk of excessive traffic under RFC 9171 §5.1.

The status information array in RFC 9171 §6.1.1 contains at least four
items. The sender writes four. The receiver checks the shape of additional
items and preserves the first four meanings. An extra position alone
cannot trigger a known indication.

## Administrative reception

[RFC 9713 §§2 and 4.1](https://www.rfc-editor.org/rfc/rfc9713.html#section-2)
separate delivery of the bundle from interpretation of the record. The
agent checks the envelope, retains its identity for duplicate handling
and releases the delivered bytes at the administrative endpoint. Its
`administrativeBundlesDelivered` scalar includes ignored records. Only
type 1 status reports are processed in this profile. A malformed record,
a BPv6-only type or a report outside the configured policy produces no
indication. A combined record requires support for every assertion.
Invalid envelope checksums still cause refusal before delivery.

`BundleEncoding::decodeReceived` keeps administrative payloads opaque at
admission. `BundleEncoding::decode` remains the strict diagnostic decoder
used by the receiving administrative element. The
[registry experiment](../../model/dtn/campaign.md#administrative-reception)
compares both outcomes on the same bytes.

## IPN endpoint profile

The model accepts routable numeric IPN endpoints and decodes both
definite-length scheme-specific arrays. It emits two elements for the
default allocator and three for a nondefault allocator. Both input forms
normalize to the same endpoint strings before source identity, service,
or route comparisons. The relay preserves the received wire bytes.
Allocator and node fit 32 bits and service fits 64. Null IPN report-to
decodes as `dtn:none`. The current profile refuses Null source and
destination and treats LocalNode addresses received on the wire as
invalid. Textual configuration accepts both numeric spellings for the
default allocator and rejects leading zeroes. The fixtures use one
administrative domain with manually assigned addresses.
[RFC 9758 §§3–6](https://www.rfc-editor.org/rfc/rfc9758.html#section-3)

The [wire control](../../../../../tests/protocol/dtn/bundle-format.md#ipn-endpoint-control)
verifies native UDP forwarding through two links and exact original
bytes at relay departure. The independent unit vectors verify output
for both allocator profiles and rejection of excess range and LocalNode
input.

## Bundle Age profile

The producer uses the configured accurate clock by default. A request
with `includeBundleAge` adds an Age block initialized to zero. An origin
configured with `zeroCreationTime` always adds that block and increments
the sequence across clock ticks. Setting `accurateClock = false` selects
that same origination policy and also changes how this node receives
bundles. Simulation time still measures local residence.
This mode excludes security, fragmentation at source, reports, queue
transfer, scheduled routing and replication. See the [handoff tests](../../model/dtn/origination.md#whole-bundle-wire-options). An incoming CRC-32C Age block carries one shortest-form CBOR
unsigned value in milliseconds. There can be only one Age block even
when the bundle uses different canonical block numbers. A nonzero
creation time supplies expiry on the configured accurate clock. With
zero creation time or an uncertain local clock, expiry occurs at ingress
time plus the remaining lifetime from Age plus one millisecond.
A nonzero creation time without Age is legal on the wire. An uncertain
receiver declines that input because it cannot determine the age. Replay within a retained
identity does not refresh expiry. The zero-timestamp profile relies
on the age reported by the configured sender.

The configured UDP convergence layer adds local residence as the
difference of the ingress and handoff DTN millisecond buckets. It
re-encodes and recalculates the Age block CRC before checking the
updated datagram size. The rest of the bundle remains byte-identical.
The model accounts for the residence it knows locally. Remote transit
time is available only through the input age or an accurate creation
timestamp. The [native fixture](../../../../../tests/protocol/dtn/bundle-format.md#bundle-age-forwarding-control)
checks exact relay bytes and independently confirms one sink delivery
through two real wired links. [RFC 9171 §§4.4.2, 5.4 and 5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.2)

## Registration failure actions

`localServiceEids` binds each service to a gate. List the local endpoints
that abandon delivery in `abandonOnFailureEids`. The default empty list
defers every failed delivery. An unknown or repeated endpoint in the
list is a configuration error.

A passive registration and an active registration with a disconnected
consumer use the same configured action. Abandonment releases payload
storage but keeps duplicate history until expiry. A deferred service
considers the oldest deliverable subject first when reactivated or when
another delivery triggers dispatch on a restored path. Reconnection
alone produces no registration event. See the [ordering examples](../../model/dtn/origination.md#registration-order).

## Hop Count forwarding profile

The producer may request `hopLimit` from 1 to 255. The default −1 omits
the block. An invalid limit returns `BUNDLE_INVALID` without consuming an
identity. A valid block starts at count zero. The first handoff copy
carries count one.


The bundle agent's `forwardHopCount` option admits nonlocal, unprotected
whole data bundles with a CRC-32C Hop Count block when the count is
strictly below the limit. Local delivery accepts equality with the
limit regardless of that option. Ineligible bundles are refused before
retention. This profile does not generate a Hop limit exceeded status
report. The option uses configured static forwarding and is incompatible
with blind UDP replication, Spray-and-Wait, and configured protection.

The agent prepares each outgoing copy from the immutable received wire.
It preserves the limit, adds one to the received count, and recalculates
the block CRC-32C. If an Age block is present, the handoff also advances
it by the known residence time. The convergence layer checks the resulting
wire length. Repeated contact submissions derive the same next count
from the original record. The local producer and the store's existing
identity-conflict policy remain outside this extension.

The [UDP protocol fixture](../../../../../tests/protocol/dtn/bundle-format.md#hop-count-forwarding-controls)
checks two transmissions of one retained record, delivery at the limit,
refusal at a nonlocal relay with an exhausted limit, opt-in disabled,
Age coexistence, and refusal when CBOR growth exceeds the permitted wire
length. The codec fixture checks matching output with both block orders.
[RFC 9171 §4.4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3)

All eight native DTN protocol fixtures and the codec and store fixtures
passed in debug and release. A control reused the UDP fixture and
configuration with the pre-change release library. It passed the six
original cases and both remote admission-refusal cases. The library
refused the newly eligible transfers before retention, so the two
relay cases and the rewritten-wire size control failed as expected.

## Previous Node profile

The bounded profile recognizes one CRC-32C type-6 block with a
`dtn` or `ipn` administrative node endpoint on unprotected whole data
bundles. A static relay strips the previous node from each outgoing
copy. With `attachPreviousNode` enabled, it attaches its own node ID
when forwarding a received bundle. Source bundles omit the block.
The source and payload stay byte-identical across forwarding.
[RFC 9171 §§4.4.1 and 5.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.1).

Replacement reuses the vacated canonical block number. Fresh insertion
chooses the smallest unused number starting at two. Both paths calculate
CRC-32C before applying convergence-layer limits. The relay retains
the received bundle unchanged and applies Previous Node, Age and Hop
Count changes to each outgoing copy using the original block offsets.
The same preparation path serves UDP and TCPCL.

The bounded profile treats an incoming node ID as descriptive metadata.
Static routes remain authoritative. For the same retained bundle
identity, the store compares the validated wire outside the Previous
Node block. The comparison preserves the first retained copy and its
expiry. Differences elsewhere remain conflicts. Protection, blind
replication and credit transfers require separate Previous Node policies.
[Native UDP Previous Node controls](../../../../../tests/protocol/dtn/bundle-format.md#previous-node-forwarding-controls).
[Native TCPCL Previous Node duplicates](../../../../../tests/protocol/dtn/bundle-tcp-previous-node.md).

## Independent wire vectors

The X-25 CRC-16 control uses the standard reflected CCITT
polynomial with initialization and final XOR of `0xffff`. The golden
primary and payload checksums are `315d` and `e60e` respectively.
They were generated by reflecting the input and result around Python's
`binascii.crc_hqx`, with the two CRC value bytes set to zero.
The same calculation yields `906e` for `123456789`.
The native fixture forwards the valid wire intact and refuses a bad
primary CRC and a damaged payload separately. The existing CRC-32C
producer, administrative, security, and mutable extension profiles
retain their prior acceptance rules. The fragment profile still
requires CRC-32C on the primary and payload blocks.
[UDP wire controls](../../../../../tests/protocol/dtn/bundle-format.md#x-25-crc-16-receive-controls).

Python `cbor2` 6.3.0 with canonical encoding and `google-crc32c` 1.9.1 independently confirmed the golden bundle and flag vectors. These were temporary verification tools. Neither is an INET dependency. This reproduces the 59-byte golden bundle and the two primary flag controls.

```python
import cbor2
import google_crc32c


def block(fields):
    encoded = cbor2.dumps([*fields, bytes(4)], canonical=True)
    return encoded[:-4] + google_crc32c.value(encoded).to_bytes(4, "big")


payload = block([1, 1, 0, 2, b"\xaa"])
for flags in (4, 0x24, 0x4006):
    primary = block([7, flags, 2, [1, "//sink/app"], [1, "//sensor/"], [1, 0], [1000, 0], 2000])
    print((b"\x9f" + primary + payload + b"\xff").hex())
```

In the golden bundle the primary CRC is `c1dee542` and the payload CRC is `6c831d64`. The CRC-32C standard check value for `123456789` is `e3069283`. The native unit test includes the full byte vectors, legal inner indefinite arrays, missing BIB and Bundle Age, exact length bounds, truncation, CRC corruption and lifetime boundaries. [BundleEncoding_1.test](../../../../../tests/unit/BundleEncoding_1.test).

## Certificate verification

Both TCPCL roles process issuer policy constraints with the initial set
`anyPolicy`. In a simulation requiring offline certificate revocation
lists, supply the trust anchors and signed lists in `tlsCaFile` and set
`tlsCheckCrl = true`. The peer and each intermediate require a current
list from their issuer. A missing list stops session establishment.
The switch defaults to false. The [policy review](../../model/dtn/tls-policy-review.md)
records the exercised chains and remaining PKIX and TLS boundaries.

The [administrative allocation and return policy](../../model/dtn/operating-policy.md)
applies to the reserved simulation contact. The [retained security example](../../model/dtn/fragment-security-order.md)
illustrates canonical reconstruction in a reference test. Protected
fragment processing is still unsupported by the production adapter.

## TCPCL sender options

By default the adapter submits a complete segment to TCP. To model a
pause during submission, set both `segmentWriteSize` (bytes) and
`segmentWriteInterval` (time) to positive values. Both default to zero.
[The writer checks](../../model/dtn/tcpclv4-qualification.md#local-write-boundaries)
distinguish refusal, which drains the segment, from termination, which
closes the unfinished stream. A pending END releases the transmission
hold only when submission finishes or the transfer is abandoned.

`minSessionKeepalive` gives the lowest acceptable negotiated interval
in seconds. Zero accepts disabled keepalives. The floor cannot exceed
the local offer. Cleartext sessions may set `advertiseNodeId = false`
to omit the local ID. The expected peer remains fixed, and mutual TLS
requires the default advertised identity. The decimal string
`initialTransferId` defaults to `"0"`. A higher value models a consumed
prefix of the ID space so a bounded run can exercise exhaustion.

## Final TCPCL refusal

A relay can decide that one TCPCL transfer is the last opportunity to
forward a bundle. Set `retireOnTcpNotAcceptable` on its bundle agent only
when TCPCL is the sole selected path for the subject. The default is
false. Under this policy a matching [Not Acceptable refusal](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.4)
(code 4) ends the attempt without retry. After the last active transfer
releases its holds, the relay discards the stored bytes and keeps the
identity until expiry. A duplicate cannot restart forwarding. No Resources
(code 2) leaves the bytes available for a later opportunity.

Under [RFC 9171 §5.4 step 5](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4),
the same forwarding assertion can follow a final refusal or a full
acknowledgement. In either case it carries reason zero. To observe it,
enable `enableForwardingReports`, request a forwarding report on the
subject and reserve a return contact. The [relay comparison](../../../../../tests/protocol/dtn/BundleAdapterChoice.test)
uses a UDP return window from 2.3 to 2.5 seconds. Reporting stays off by
default. The simulation makes no deployment recommendation.

## Scheduled UDP forwarding

[RFC 9171 §5.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4)
leaves route selection to the implementation. ARDORA models a directed
contact plan, estimated service time and peer filtering. By default each
node submits a retained bundle at most once. Local withdrawal notices and
one optional source recovery are ARDORA policies. These choices imply
neither CCSDS SABR conformance nor successful remote receipt.
The [routing cases](../../../../../tests/protocol/dtn/bundle-scheduled-routing.md)
exercise a limited node mapping, including only decimal two-component IPN
addresses in the supported range. [RFC 9758](https://www.rfc-editor.org/rfc/rfc9758.html)
defines broader IPN semantics. Existing encoding, status-report policy and
identity retention remain in force.

## Plain fragments with opaque private blocks

| Clause | Implemented behavior and evidence |
| --- | --- |
| [RFC 9171 §§4.2.4 and 4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.4) | Check the canonical block number and checksum before using its control flags. The retained private block range is 192–255, with CRC-16 or CRC-32C. These blocks remain opaque. |
| [RFC 9171 §§5.6 and 5.10](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.6) | Apply the unprocessable-block removal or deletion flag after wire validation. Deletion takes precedence over removal. Enabled unsupported-block status reports carry the subject's extent when it is a fragment. |
| [RFC 9171 §5.8](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.8) | Copy retained extensions to the absolute offset-zero child and replicate flagged blocks on each child. Rebuild the primary and payload checksums, preserve each copied block's checksum, and keep child offsets relative to the original ADU. |
| [RFC 9171 §5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.9) | Match bundle identity and metadata, retain the first bytes of each material extent, and deliver once after full coverage at an active local service. The bounded profile requires exact serialized agreement for repeated private metadata. |

The [fragment profile and evidence](fragment-reassembly.md) describe the
wire vectors, resource limits, and remaining extension and security
scope. The local rules for byte accounting and exact metadata agreement
are profile choices.

Follow the [feature map](features.md) to the [checks](checks.md) and [fixture map](../../model/dtn/coverage.md#standalone-fixture-map).

## Sources for the standalone fixture map

The C1 table above describes the initial codec. Later fixtures also exercise forwarding, reassembly and reports. The following catalogs cover selected checks.

| Source | Role |
| --- | --- |
| [RFC 9171](../../standard/rfc/rfc9171/catalog.md) | Bundle format and processing |
| [RFC 9172](../../standard/rfc/rfc9172/catalog.md) | BPSec block semantics |
| [RFC 9173](../../standard/rfc/rfc9173/catalog.md) | Default contexts and example vectors |
| [RFC 9174](../../standard/rfc/rfc9174/catalog.md) | TCPCLv4 session and transfer |
| [RFC 9713](../../standard/rfc/rfc9713/catalog.md) | Update to RFC 9171 administrative record handling |
| [RFC 9758](../../standard/rfc/rfc9758/catalog.md) | Updated IPN endpoint syntax and comparison |

## Producer cancellation

The [operating policy](../../model/dtn/operating-policy.md#canceling-a-queued-transmission-bp5-098)
allows the originating producer to cancel a waiting outbound whole
bundle before transport commitment. The whole-bundle report codec also
accepts deletion reason 3. Fragment reports retain their existing reason
constraints. Requests for retained copies after submission remain outside
the implemented cancellation window, so the broader cancellation rule
in [RFC 9171 §5.12](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.12)
is only partially covered.
