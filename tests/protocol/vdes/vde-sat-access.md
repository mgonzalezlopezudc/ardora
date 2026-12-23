# Satellite random access and short data

The vessel selects complete five-slot mode-20 starts from the active board's RAC blocks. The selection interval in Message 10 counts units of 15 slots and includes offset zero. In the default map the first block supplies 35 starts. Offsets 175 and 180 select the first two starts in the next block. The co-site coordinator checks the full selected interval before RF admission. Only a submitted RF burst consumes the per-vessel rolling quota.

```mermaid
sequenceDiagram
    participant Vessel
    participant Satellite
    Vessel->>Satellite: #33 in RAC of subframe j
    Satellite->>Vessel: #34 in ASC of j+1
    Satellite->>Vessel: #14 in ASC of subframe k
    Vessel->>Satellite: #36 in RAC of k or k+1
    Satellite->>Vessel: #11 in ASC of subframe m
    Vessel-->>Satellite: #21 lost on the first attempt
    Satellite->>Vessel: #11 in the next ASC after timeout
    Vessel->>Satellite: #21 in either legal response RAC
```

| Fixture | Evidence |
|---|---|
| `M20922VdeSatRac` | Independent legal starts across RAC blocks, including the guard boundary. Four actual candidate admissions are denied before RF. A fresh request sends with a quota of one. |
| `M20922VdeSatRacLimit` | Three RF starts consume the quota. A fourth proceeds after the oldest start ages out. Graceful restart and crash during the third burst preserve the timestamp. |
| `M20922VdeSatMacVersion` | A scoped future #10 blocks RF only when the corresponding board activates. Previous settings return on fallback. A foreign #10 has no effect. |
| `M20922VdeSatPaging` | Clean response, recovery after co-channel loss of the first response, and two expired windows. Class 2 blocks #21 and permits an actual #36. |
| `M20922VdeSatShortUplink` and `M20922VdeSatShortDownlink` | Both acknowledgment variants, payload bytes, one-byte uplink and 23-byte downlink limits, ACK on the last mapped resource, late ACK, in-window NACK, and one result per submission. |
| `M20922VdeSatPriority` | Higher-priority AIS, ASM and TER commitments through the coordinator defer selected SAT starts. A later legal start reaches RF. |
| `M20922VdesOwnEquipmentReception` | Sixteen pairs of actual local RF and arriving RF under conservative and ideal isolation. The same-service satellite case uses an independent scripted downlink. |

The deadline includes the final complete response opportunity's RF duration and the maximum one-way delay. A negative acknowledgment or missing response terminates the current request and allows the next queued request to proceed. No post-RF retransmission is scheduled for short data.

## When the next downlink may start

In [M20922VdeSatShortDownlink](M20922VdeSatShortDownlink.test), the satellite
queues two 23-byte messages for ship 244001001. Message 14 requests a reply
and carries repeated `0x5a` bytes. Message 16 carries repeated `0xa5` bytes.
The ship must receive both from satellite 1 in that order. Request 3,
at 24 bytes, fails immediately. The probe distinguishes that rejection
from the completion of request 1 before comparing the second radio start
with the first completion time (M.2092-2 A5-3.2).

| Run | First request | Event that permits the next transmission |
|---|---|---|
| 0 | Success | Original ACK arrival ends |
| 1 | No ACK | Timeout after loss of the reply |
| 2 | No ACK | Timeout before the late reply arrives |
| 3 | No ACK | NACK arrival ends at the last legal opportunity |
| 4 | Success | ACK arrival ends at the last legal opportunity |

At seed 0 the final five-slot reply opportunity starts at slot 3770.
The fixture adds the Link ID 20 airtime (263/2100 s) and the one-way
propagation time for 3,000 km. The resulting timeout is
100.668578351427 s. The last legal reply at the fixture's 600 km range
arrives earlier, at 100.660572813142 s.

## Short uplink completion

The [five short uplink runs](M20922VdeSatShortUplink.test) distinguish
normal acknowledgment, loss, late acknowledgment, negative acknowledgment
and success at the final opportunity. For a received reply the completion
time must equal the end of its arrival at the ship. For loss or a late
reply the deadline is the start of slot 3135 minus the 2 ms lead plus
Link ID 32 airtime and the propagation allowance for 3,000 km. The second
request must wait until completion. Distinct bytes and request identifiers
make a duplicate delivery or a swapped outcome visible.
