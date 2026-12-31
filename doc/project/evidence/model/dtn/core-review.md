# TCPCL Core evidence review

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

A useful follow-up pair would reset the same session before the incoming
transfer ID is fully available and after it is available, checking that an
incoming indication is emitted only when its ID can be identified, while
the outgoing failure and remaining bundle holds are separately observed.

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
