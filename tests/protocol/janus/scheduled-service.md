# JANUS single-repeat sender scheduling

The original 27 scenarios below are supplemented by runs 27–29. Runs 27 and 28 send a three-frame chain using Annex C index 3 (12 s), with fixed and adaptive sensing respectively. Departures occur at 2.2, 14.2 and 26.2 s. Each preamble arrives 0.1 s later and delivery follows after another 1.1 s. Run 29 omits the final follower and checks that the second appointment expires without another transmission. The first follow-up repeats the announcement, so the peer predicts only the next interval. The originally invalid repeat-index case now uses index 0, whose 3 s interval cannot fit the baseline and the 2.2 s preparation period.

U1-C4 · `JanusMac: implement supported sender scheduling service` · [Protocol fixture](JanusScheduledService.test)

Set `singleRepeatService=true` on a `JanusMac` with fixed background sensing and the original JANUS band. Queue a valid 64-bit baseline carrying `JanusScheduleReq` and packet version 4 repeat index 2. Give it a new nonzero ID. Queue a second baseline with the same ID, the follow-up role, the schedule flag cleared, and the same observation fields. The [approved service contract](../../../doc/project/evidence/model/janus/scheduling-design.md) specifies the local metadata, field values and radio timing. The request tag is local to the MAC. The default configuration uses the existing access path.

Annex C index 2 gives 9 s from the radio’s confirmed announcement start. The sender consumes each appointment once. Peer occupancy uses the arrival clock.

```mermaid
sequenceDiagram
    participant Q as Sender FIFO
    participant M as Sender MAC
    participant R as Sender radio
    participant P as Peer 150 m away
    Q->>M: Announcement queued at 0 s
    M->>R: Ordinary access starts TX at 2.2 s
    R-->>P: Announcement arrives at 2.3–3.4 s
    Note over P: Predict occupancy over [11.3, 12.4) s
    Q-->>M: Follow-up available at head
    Note over M: Sense from 9.0 s through 11.2 s
    Note over M: Final +1 observation precedes the +2 deadline
    M->>R: Send once at 11.2 s if eligible
    R-->>P: Follow-up arrives at 11.3–12.4 s
```

In the fixture, seed 0, a 1 ns clock and fixed geometry give an exact 100 ms propagation delay between the sender and peer. The fixture injects full packets into the real FIFO and asserts radio departure times, reception start timestamps carried by delivered packets, on-air schedule bits and CRC, and MAC terminal outcomes. Case numbers below are OMNeT++ run numbers.

| Runs | Stimulus and expected result |
|---|---|
| 0, 1, 22 | The follow-up reaches the FIFO early, at ordinary event priority on the deadline, or 1 ns before it. Each departs at 11.2 s and arrives at 11.3 s. It carries the same 26-bit observation and clears the schedule fields. Only the original announces an interval. |
| 2, 3, 9 | Late, absent and wrong-ID follow-ups produce one missing outcome at 11.2 s. The late and wrong-ID packets drop, as does a reused announcement ID. In run 3 a peer queues an ordinary packet and departs at 20.3 s with no inherited second occupancy interval. |
| 4, 17–19 | Interference in the last sensing window causes expiration. A separate interferer ends at 10.1 s or 1 ns later, so the final busy observation ends at 10.1 s or 10.2 s. The first leaves exactly the 1.1 s guard and permits departure. The second expires. A below-threshold reservation decoded at 11.2 s still blocks the prospective departure interval. |
| 5–8 | A visible emergency before or at the deadline cancels the follow-up. An emergency queued 1 ns after a successful departure waits until 12.3 s. One queued early behind the held follow-up also waits until 12.3 s. |
| 10, 11 | An ordinary transmission ends at the 9 s preparation instant. Sensing starts when the head is the held follow-up. When the TX-end callback takes another ordinary packet synchronously, the appointment expires as unavailable and that ordinary packet retains access. |
| 12–14 | Drive a peer access attempt whose candidate ends at the predicted interval start, starts at its start, or reaches the interval end. The first candidate can depart at 10.2 s. The other cases retain busy observations through the window ending at 12.4 s, show a clear window ending at 12.5 s, and depart later under ordinary contention. |
| 15, 16, 20, 21, 23 | Reject invalid CRC, protocol, interval encoding, orphan follow-up and unrepresentable deadline without emitting an announcement. With the opt-in disabled a tagged announcement goes through ordinary access with no local outcome. Teardown runs with deadline and observation pending. Loss of RX during preparation expires the appointment and releases the stale follower when reception mode resumes. |
| 24 | Delay the first transmission using interference. Measure the actual start, then check all 22 sensing windows, departure 9 s later and reception after another 100 ms. |
| 25 | Delete the sender during preparation. Check both timer events disappear and continue simulation beyond the deadline. |
| 26 | Queue a CRC-correct version 3 packet locally. Require a drop without observation, appointment or transmission. |

## Reproduce the standalone checks

After building both modes and activating the environment, run from the ARDORA root.

```bash
MODE=debug tests/run-test tests/protocol/janus/JanusScheduledService.test
MODE=release tests/run-test tests/protocol/janus/JanusScheduledService.test
```

Both modes check all 30 scenarios. Runs 1 and 6 have identical transmission times. The packet data and outcome distinguish successful repetition from emergency cancellation.
