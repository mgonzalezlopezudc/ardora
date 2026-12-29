# Phase B protocol evidence

A scripted TCPCLv4 peer reproduced a missed refusal in both builds of
`0754e9f4`. After the local sender transmitted `SESS_TERM`, the peer
sent a new `XFER_SEGMENT` before replying to the termination. The local
sender entered Ending and emitted no refusal. The peer was still
waiting for the first refusal when TCP failed at 22.00100472 s.

The [requirement map](requirements.csv) follows all 49 bounded findings
from the [reference candidate reassessment](../reassessment/README.md).
It carries forward their clause identifiers, group references and
candidate limits. Each row points to relevant current fixtures and
identifies the material change or the remaining boundary. The baseline
for the comparison is commit `0754e9f4` plus the Phase B checks below.
The editions are ITU-R M.1371-6 for AIS, ITU-R M.2092-2 for VDES, RFC
9171 for BPv7 and RFC 9174 for TCPCLv4. These are additions to the
evidence for the documented profiles.

| Disposition | Requirements |
|---|---:|
| Additional Phase B comparison | 6 |
| Existing development comparison addresses a candidate limit | 7 |
| Remaining discriminating test identified | 24 |
| Codec or configured profile limits the claim | 9 |
| Simulation model limits the claim | 3 |
| **Total** | **49** |

The six Phase B rows share three fixtures. A sharper comparison can
support several requirements while leaving other conditions in the same
requirement open. The 24 test opportunities point to a specific stimulus
or control that could change an inference. They range from confirming
that a rejected grant actually reached a receiver to measuring frequencies
across a fixed set of eligible random-access slots. The limits on TLS
trust policy, accepted CBOR encodings and modeled radio behavior remain
visible in their own rows. For example, V55 retains observed interference
losses on weak links even where the modeled power flux density satisfied
the regulatory mask. A study with receiver feedback evaluates the selected
receivers and observation times in that study. [Uncoordinated sharing
evidence](../conformance-current/v55-uncoordinated.md), [receiver feedback
study](../coexistence/README.md).

## Executable comparisons

| Requirement | Stimulus and required observation |
|---|---|
| A44, A47 | In two runs, the stationary Class B SO station sends five Message 18 reports while the shore slot is clear or reserved for another transmission. Join each report to the ship's RF departure and the shore reception by identity, carrier, start time and propagation delay. Check stationary speed, autonomous mode and the communication state carried by the RF packet. The capture still uses the shared packet decoder. [Fixture](../../tests/protocol/ais/M13716AisClassBSoReporting.test) |
| T07 | In case 45, the peer sends the real Transfer ID first with a cumulative length one byte short, then with the correct length and the wrong START flag. It requires a separate `MSG_REJECT` with reason 0x03 and header 0x02 for each. Only the valid ACK may complete the transfer. RFC 9174 §5.1.2 defines Unexpected Message rejection and §5.2.3 defines the ACK fields. This is the selected handling of a malformed ACK on an active Transfer ID. [Fixture](../../tests/protocol/dtn/BundleTcpSession.test) |
| T12 | In case 49, the peer reads the sender's `SESS_TERM` before pipelining START and END for transfer 9. The initial attempt requires `XFER_REFUSE` reason 0x06, Session Terminating. The crossed continuation requires a second refusal for the same ID. The peer returns the matching termination reply after both and checks the TCP FIN. RFC 9174 §6.1 (p. 43) defines the Ending transition and new-transfer refusal. Section 5.2.4 (pp. 40–41, Table 6) gives the reason code and requires refusal of crossed segments. [Fixture](../../tests/protocol/dtn/BundleTcpSession.test) |
| V34, V35 | Observe every decoded uplink fragment ordinal through single and consecutive lost-feedback conditions. Require all original ordinals in order and allow exactly the independently induced losses to repeat after feedback. Verify every RF fragment of the later transfer against the new 700-byte offer so stale fragments cannot satisfy the recovery observation merely by using the same ordinals. Coverage remains limited to decodable session fragments and the configured loss schedule. [Fixture](../../tests/protocol/vdes/M20922VdeTerAckLoss.test), [probe](../../tests/protocol/vdes/VdeTerSessionTestSupport.h) |

In the baseline implementation, `BundleTcpCla::receiveMessage` branches
on Ending after handling a termination message. That branch handles an
incoming `MSG_REJECT` and consumes all other messages without a wire
response. Case 49 exercises that branch with a live connection before
the peer acknowledges termination. The control evidence concerns
clean termination with a new incoming transfer. The existing crossed
`SESS_TERM` case continues to exercise simultaneous termination
initiations. [Baseline
source](https://github.com/mgonzalezlopezudc/ardora/blob/0754e9f4/src/ardora/applications/dtn/tcpcl/BundleTcpCla.cc#L589-L604).

## Correction and verification

The [TCPCL endpoint](../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.cc)
now answers a new START in Ending with reason 0x06. If another segment
of the refused transfer was already in flight, it receives the same
refusal. The endpoint counts one rejection for the transfer, admits no
payload and still waits for the termination reply. A previously unfinished
incoming transfer remains an interruption even if a new START crosses it.

The original 49 cases and the new case passed with the rebuilt endpoint
in debug and release. Both builds also passed the enhanced AIS and
VDE-TER checks. The table shows how the same stimuli behaved before
the fix, using OMNeT++ 6.5.0 and INET 4.8.0 throughout.

| Fixture | Debug | Release |
|---|---|---|
| `M13716AisClassBSoReporting.test` | 2 runs passed | 2 runs passed |
| `M20922VdeTerAckLoss.test` | 7 runs passed | 7 runs passed |
| `BundleTcpSession.test` | Case 49 failed at phase 4 waiting for the first refusal | Same failure and time |

The candidate group IDs and all 49 rows reconcile with the frozen
reassessment. The primary-source check used the indexed archive for
the added comparisons and selected candidate limitations, including
AIS A7-3.16, VDES A4-4.18 and RFC 9174 §§5.1.2, 5.2.3, 5.2.4 and 6.1.
Candidate readings and assertion-group evidence carry forward for the
remaining rows. The comparison was one reviewer pass over the current
fixtures, the candidate findings and their affected dependencies.
