# JANUS baseline observation gateway handoff

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U6 maritime integration plan](../../../../../plan/pending/u6-maritime-integration.md)

## Selected event and provenance

The selected event is receipt of the independently specified baseline tuple
with version 4, class/user ID 1, application type 0, application data
`0x200000000`, mobility false, schedule false, transmit/receive true and
forwarding false. Its eight serialized bytes are
`42 01 02 00 00 00 00 11`. This is a deliberately narrow simulation event
identity. The gateway must not infer the sender's identity, generation time,
sensor measurement or a deployment-specific meaning from that tuple. The
reference vector and ANEP-87 format provenance are in the
[baseline format evidence](../../../../../tests/protocol/janus/baseline-format.md).

The adapter maps only that exact tuple to a project-local
observation payload containing the event code byte `01` followed by the
eight received baseline bytes. Configure a nonzero gateway-owned source ID,
start its sequence at zero and use the exact MAC-delivery time as the record
creation time. Treat all other tuples as unsupported events. The resulting
delay starts at gateway receipt. The event byte and the nine-byte payload are
an application convention for this model, and are not an allocated JANUS
application format or a transfer of arbitrary JANUS cargo.

## Production path and ownership

`JanusNode` fixes `app: JanusApplication`; the submodule cannot be replaced
by setting a typename. Its `mac.packetOut` gate connects to `app.in`.
`JanusMac` checks the received protocol, version, packet error and CRC before
delivering the owned packet through this gate. `JanusApplication` emits
`baselineReceived` and deletes the packet. Its signal is an observation and
is not an ownership transfer.

The selected composition uses a dedicated JANUS receive compound beside a
stationary `StandardHost`. The JANUS event consumer owns the mapping,
gateway source ID and sequence. Its `mac.packetOut` receives the owned
validated baseline packet. After matching the complete tuple, it constructs
an observation with payload `01 42 01 02 00 00 00 00 11`, source ID 77
in the fixture, sequence 0 for the first generated event, and MAC-delivery
time as creation time. It transfers the new record by `sendDirect` to an
`@directIn localIn` gate on a UDP forwarding `IApp` in the host. The
forwarder owns a UDP socket and immediately submits the received packet to
the configured local destination. The existing fixed `JanusNode.app`
remains unchanged, and the two components need the same physical position.

The forwarder's normal destination in the adapter is the local
`MarineObservationGateway` ingress UDP socket. Its existing bounded FIFO
is the one queue owner and supplies availability, age, byte capacity,
pacing, forwarding and stop accounting. The event consumer and its UDP
forwarder do not buffer records. A destination sink remains independent of
the gateway and counts unique received records.

The event consumer increments its sequence once for each successfully
constructed record and before handing that record to the local gate. A later
UDP loss or gateway overflow does not reuse an identifier. Reject a matching
event if `MarineObservationCodec::encodeTimestamp(simTime())` reports a
negative, overflowing, or nonintegral nanosecond timestamp. Such a rejection
does not consume a sequence number. Reject all unmatched tuples before
sequence allocation. Before wrapping the 64-bit sequence, stop with an
explicit error as the existing observation source does. Track
`baselineReceived`, `unsupportedEvent`, `unrepresentableTime` and
`generated` at the event consumer, UDP local submissions at the forwarder,
and gateway ingress/admission/submission and destination delivery in their
own components. A local UDP submission does not guarantee gateway admission.

## Production verification

`MaritimeJanusGateway` adds `MarineJanusReceiver`, its event mapper, and the
UDP forwarder. The forwarder resolves its local and gateway loopback IPv4
socket endpoints at application initialization. The mapper checks the
forwarder's type at setup. These modules use a fixed, always-on topology.
The existing UDP gateway retains its FIFO and its own lifecycle behavior.

The [protocol fixture and review](../../../../../tests/protocol/maritime/janus-gateway.md)
passed six scenarios in debug and release. A CRC-invalid version 4 frame and
a CRC-correct version 3 frame each reached the receive MAC and produced no
record. A later valid frame reached shore with sequence zero in both cases.
See the [verification record](../janus/results.md) for build details.
