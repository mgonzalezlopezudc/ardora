# BPv7 and TCPCL Core evidence review

> **Kind:** review · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [TCPCL qualification](tcpclv4-qualification.md), [mandatory checks](mandatory.md)

A reset can interrupt a transfer even after the local adapter has handed
a complete segment to TCP. The distinction matters because a peer that
reads a prefix cannot tell whether the adapter has submitted the remaining
bytes. The two cases require different observations.

## Loss during a duplex transfer

For **TC5-094**, the [requirements catalog](../../standard/rfc/rfc9174/requirements/tcpcl-transfer.csv)
requires a failure indication in each affected direction when the connection
closes mid-transfer. The [production adapter](../../../../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.cc)
clears transfers when a session closes. The [bundle agent](../../../../../src/ardora/applications/dtn/BundleProtocolAgent.cc)
emits direction-specific signals with the transfer ID and adapter. The
[mandatory report](mandatory.md#failure-during-a-duplex-transfer) and
[observation ledger](../../../audit/campaign/observations.csv) record
BundleTcpSession run 53. A reset with outgoing transfer 0 unacknowledged and
incoming transfer 7 incomplete produces one failure for each direction.
Runs 54 and 55 cover a crossed START and a truncated segment. Run 51 is a
successful control. The [campaign record](../../../audit/campaign/qualification-a1d4a9a2.csv)
reports the 56-case fixture passing in release and debug.

The closure comparison below adds the shorter prefix, where the incoming
transfer ID cannot be identified, alongside the outgoing failure and
remaining bundle holds.

## Partial submission remains open

For **TC5-065**, a refused sender must finish its current segment. For
**TC5-103** and **TC5-104**, termination mid-message requires omission of
the termination message and TCP closure. The
[adapter](../../../../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.cc)
constructs the complete segment before `sendBytes`. The method `sendTransport` submits
its bytes in one `TcpSocket::send` request. The
[existing refusal cases](mandatory.md#tcpclv4) observe delivery after a
peer refuses on a prefix, but do not establish that the sender had
unsubmitted message bytes at refusal. A split read at the peer alone cannot
create that state. The [ledger](../../../audit/campaign/observations.csv)
therefore records TC5-065 as partial, and the mandatory report identifies
the two termination decisions as open.

To discriminate these requirements, first add a transport interface that can
pause after a known prefix while leaving the remainder unsubmitted. Pair a
refusal at that pause with a no-refusal control and compare the complete
segment bytes, subsequent segments and transfer outcome. Separately pair
termination at the same pause with termination after the complete message.
Observe the TCP byte stream and closure, requiring no termination message
in the former case. Both proposed checks depend on defining how production handles a partial write.

## BPv7 normal paths and boundaries

The [paired replay](../../../audit/campaign/qualification-core-37531b93.csv)
includes all 42 reassembly cases, six reporting cases and two previous-node
cases per build. [Reassembly](../../../../../tests/protocol/dtn/BundleReassembly.test)
runs 40 and 41 separate the incomplete identity from the completed one,
check the byte-zero carrier and follow the holds through registration and
delivery (BP5-069, BP5-092 and BP5-093). The
[report controls](../../../../../tests/protocol/dtn/BundleReportDefaults.test)
compare suppression with reserved capacity. They cannot establish the
operator's traffic assessment for BP5-006. The
[receiving adapter](../../../../../tests/protocol/dtn/BundleTcpPreviousNode.test)
exercises acceptance and duplicate handling. BP5-026 remains partial
pending broader qualification with an independent peer. These results
leave both profiles at Survey.

## Implementation dependencies and bounded paths

The four forwarding implementation priorities have distinct prerequisites.
`handleAccepted` selects a local service or creates a nonlocal forwarding
record. It does not represent forwarding after a local delivery procedure,
so BP5-017 and BP5-018 need per-bundle membership and forwarding-target
state. BP5-047 needs a forwarding failure while membership still applies.
The current dispatch branches exclude that combination. BP5-098
needs an application cancellation operation and a retained originating
bundle. The [profile review](profile-review.md#reception-delivery-and-reports)
describes the existing local-delivery evidence and these limits.

For TC4-127 and TC4-129, `sendSessionInit` writes an empty extension list.
Incoming extension parsing and unknown-item controls do not establish the
layout or reserved flags of an emitted item. An emission policy and an
independent peer observing its bytes are needed. TC4-114, TC4-122 and
TC4-125 instead require the negotiation alternatives identified in the
[mandatory report](mandatory.md#tcpclv4).

TC5-024 is unreachable in the present session contract. The adapter starts
at ID zero, permits at most 64 distinct outbound attempts per session,
and resets both the attempted set and the counter when clearing the
session. Completion increments the counter before selecting the next
transfer, but the limit ends the session long before the 64-bit space is
exhausted. A seeded counter alone would bypass this invariant. Testing
resource-exhaustion termination requires a change to the allocator or session contract. The requirement remains unresolved outside this
bounded profile.

The mandatory report links literal bundle encoding, peer
session establishment and segmented transfers to their respective cases,
while the independent TCPCL qualification adds a separate implementation
and wire peer. These observations do not make unsupported profile paths
or the partial-submission cases above conformant.

## Closure before the incoming ID is complete

[BundleTcpSession](../../../../../tests/protocol/dtn/BundleTcpSession.test)
compares runs 55 and 56. Both leave outbound transfer 0 unacknowledged and
close after sending a prefix of a reverse START. Run 55 supplies the full
ID 7 and a truncated segment. Run 56 ends one octet before the ID is
complete. The observer requires one transmission failure in each run, one
reception failure only in run 55, and no stale Forward pending or TCP
segments pending holds on the retained outbound record. The peer sends the
prefix before FIN. No separate counter measures how many bytes the
receiving application consumes before closure.

With the fixture extension on revision `37531b93`, all 57 selected runs
passed in both release and debug with matching ARDORA and INET libraries.
The earlier sealed 56-case campaign remains identified separately above.
