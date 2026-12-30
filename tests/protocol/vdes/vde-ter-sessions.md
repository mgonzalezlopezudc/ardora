# Reliable terrestrial uplink sessions

The application submits a single unsigned segment through `VdeSocket::sendSegment`. Its four-byte segment header carries the type, 14-bit transaction sequence and 16-bit application length. Link ID 17 leaves 215 bytes per fragment after the message header and block CRC. A 65,535-byte payload therefore uses 305 fragments. Each frame has its own count and positions. The wire fragment number is the low eight bits of the segment ordinal. Transmit history records the ordinal and the actual RF outcome for each announced position.

```mermaid
sequenceDiagram
    participant Ship
    participant Shore
    Ship->>Shore: Message 90 on RAC
    Shore->>Ship: Message 4 on ASC
    Note over Ship,Shore: Grant activates at the decoded absolute frame
    Ship->>Shore: Messages 74, 75 and 76 on assigned DC
    Shore->>Ship: Message 13 and 4 in one assigned DSCH block
    Ship->>Shore: Selective retry and new fragments in renewed frame
    Shore->>Ship: Final Message 13 on assigned DSCH
```

The receiver reports a missing first position with bit 0. If only position ten is missing, its mask is `0x0200`. One message CRC covers the entire compound information block, including its type-81 padding. The receiver can use a surviving middle or end header to establish the count. It sends no acknowledgment if every header in the row is lost. If its next acknowledgment covers that row, it uses `0x3fff`.

The transmitter applies the three masks to its saved frame positions. A decoded renewal permits data RF in its activation frame. Each of the next three frames remains protected after actual use for resource observation. The transmit session independently counts three absolute frames from the first missed acknowledgment. It accepts a matching response through the applicable arrival margin. A final lost acknowledgment can therefore leave one delivered segment at shore and one failed send result at the vessel. An explicit EDN of 3 ends an incomplete transfer. An acknowledgment missing its required renewal ends it at the current DSCH receive deadline.

The [session probe](VdeTerSessionTestSupport.h) checks every expected
delivery by source, destination, length and bytes. It also checks the final
number of callbacks at shore and both ships, including zero at unintended
recipients. For example, concurrent requests deliver 1,200 and 1,201 bytes
to shore in either order. A third delivery of any length fails the run.
The same checks apply to controlled relay, broadcast and downlink traffic.
Segment-only scenarios reject short-data callbacks as well.

| Fixture | What it checks |
|---|---|
| `M20922VdeTerFragmentation.test` | 211, 212, 500 and 65,535 bytes through the allocated RF path. The maximum-length case loses ordinal 255 while wire values zero and one arrive, then recovers 255. Every completed payload is compared byte for byte. A 65,536-byte request is rejected. |
| `M20922VdeTerFragmentLoss.test` | First, middle and last fragment interference, actual NACK and grant in the same DSCH, complete loss of a frame, retry exhaustion followed by delayed feedback and fresh access, and an AIS transmission introduced after the frame count was announced. |
| `M20922VdeTerAckLoss.test` | Radio loss of a final acknowledgment and of a compound acknowledgment/grant. Independently removes either constituent between successful radio reception and MAC processing. Verifies recovery from an older mask, three successive missed acknowledgments, missing-renewal failure and successful fresh access. |
| `M20922VdeTerSessionConcurrency.test` | Overlapping frames from two vessels on different logical channels with independent payloads and terminal results. |
| `M20922VdeTerSessionLifecycle.test` | Shuts down or crashes a vessel after actual data RF and restarts it. The incomplete segment expires at the peer and a new request delivers independently. |
| [VdeTerRepeatedRestart.test](VdeTerRepeatedRestart.test) | Four interruptions on one vessel per run. Restart before the next reserved slot in one run and after both request deadlines in the other. |

The fixtures still need the exact known-AIS reductions from 14 positions to 13 and to one, a ship receiving a competing active grant during its own session, and a later historical `0x3fff` observation after an entirely lost row with a separately issued later grant.

## Interrupting a transfer with another request queued

The [repeated restart fixture](VdeTerRepeatedRestart.test) keeps the shore
running while the ship alternates between graceful shutdown and crash.
The ship requests a 1,200-byte segment and queues a second segment. One
microsecond after the first fragment finishes, the probe checks the next
transmission timer, the grant, the equipment reservation and the protected
reply slot. It then stops the ship.

One simulation tick later, the MAC must have no scheduled timers.
The probe keeps the application socket listening during shutdown so it
can count exactly one interruption per request. A crash must produce no
callbacks. In run 0 the vessel restarts after 1 ms, while the next data
slot is still in the future. In run 1 it waits 31 s, past both deadlines.
Neither restart may retain the old equipment commitments or bulletin.

The shore still sends a combined acknowledgment and renewal in the
original reply slot. The probe observes that transmission even when the
ship is down. The vessel must stay silent until the fresh request.
Each new segment needs its own request, grant and acknowledgment. Only
the four fresh payloads may reach the shore application, once each in order.

## Continuation after 14 fragments

[M20922VdeTerContinuation](M20922VdeTerContinuation.test) tests M.2092-2
A4-4.17 with a one-byte difference. At Link ID 17 the 14 fragments carry
14 × 215 = 3,010 bytes. The four-byte segment header leaves 3,006 application
bytes. One more application byte requires a new frame.

The fixture selects lane 2 so all 14 positions are usable. The probe checks
the actual assignment of logical channels 5 and 6, fragment numbers 0–13,
the continuation flag in Message 76 and all three acknowledgment masks.
For a renewal the next frame carries just one payload byte in Message 74,
with fragment number 14 and the continuation flag clear.

| Run | Direction | Application bytes | Expected first-frame response |
|---|---|---:|---|
| 0 | Ship to shore | 3,006 | ACK alone, no renewal |
| 1 | Ship to shore | 3,007 | ACK and assignment in one data signalling packet |
| 2 | Shore to ship | 3,006 | ACK alone, no renewal |
| 3 | Shore to ship | 3,007 | Shore sends an advance assignment on ASC before the next frame. The ship sends the ACK on the assigned signalling slot. |
| 4 | Ship to shore | 3,007 | Scripted ACK with end delivery notification (EDN) 3 and no assignment |
| 5 | Two ships to shore | 3,007 and 700 | ACK and renewal for the first ship while the second requests the same resources |
| 6 | Two ships to shore | 3,007 and 700 | Shore-generated ACK with EDN 3 and no assignment because the competing ship holds a future allocation |

Runs 0–3 require one byte-exact delivery and success on the final ACK.
In run 4 a test channel replaces the first compound response at the shore
radio input, preserving all three zero masks. The radio sends the modified
ACK. The ship must report `VDE_NO_ACK` after that burst and before the
slot ends, without sending the remaining byte. No application may receive
the partial segment. This exercises the ship's handling of the permitted
denial.

In run 5 the second ship submits its request at 8 s, before the first
ship receives its continuation acknowledgment. Its grant must use the
same channel pair in a later frame. The shore must receive both complete
payloads. This checks contention while the incumbent can renew its grant.

Run 6 sets the allocation delay to four frames and submits the competing
request at 12.8 s. Let F denote the first ship’s data frame. The shore
issues the second ship’s grant in frame F−1, before the first ship uses
its lane. The original grant covers F through F+2. The competing grant
activates at F+3, which overlaps the protection interval a renewal would
require (F+1 through F+3). The shore therefore sends Message 13 alone in
the first ship’s DSCH, with all acknowledgment masks zero and EDN 3.
The probe verifies the actual ASC grant and DSCH denial, failure of the
first ship in that slot, no further data from that ship, no partial
segment delivery, and successful byte-exact delivery by the second ship.
No test channel modifies the packets in run 6.
