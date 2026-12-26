# Terrestrial random access and short data

The ship takes its controlled simplex RAC opportunities from the active decoded bulletin. Mobile Tx permission, the per-frame allowance, local observations and the shared equipment checks apply before admission. Selection uses the first cumulative group of preferred candidate tiers with at least eight starts and draws uniformly from that group. A failed search or final admission can trigger three further search intervals.

```mermaid
sequenceDiagram
    participant Ship
    participant Shore
    Shore->>Ship: Bulletin specifying RAC, ASC and access conditions
    Ship->>Shore: Message 92 on selected RAC
    Shore->>Ship: Message 13 on its first usable ASC
    Note over Ship: Check peer and the window captured for actual RF
    Ship->>Shore: Message 93 on RAC
    Note over Ship: Complete unacknowledged service on local RF end
```

In the Link ID 17 profile, #92 and #93 carry at most 217 and 218 application bytes. An acknowledged send holds its peer's next acknowledged submission until success or terminal failure. The #92 retry number advances only after a response timeout or a matching negative acknowledgment. The sender retains the access interval captured at the start of the actual burst. The shore selects its reply opportunity from its own advertised interval.

An accepted #0 comes from the current bulletin's controller on its ASC. A nonzero interval is in hexslots, with six physical slots per hexslot. A zero interval uses the bulletin. The latest accepted override replaces that controller's current override for a seeded duration of 4–8 minutes.

| Fixture | Observed behavior |
|---|---|
| `M20922VdeTerRacSelection.test` | Both submissions must transmit once in their first eligible interval, complete successfully at RF end and deliver the six expected bytes to shore. |
| `M20922VdeTerRacTiers.test` | Five runs at seed set 0 use actual ASM bursts and decoded AIS reservations to check the rank of the same legal RAC slot. The cases cover all channels free, one or two observed ASM channels, and one or two reusable AIS channels. Each variant subsequently completes a short-data transmission. |
| `M20922VdeTerShortData.test` | Two acknowledged sends to one peer and an unacknowledged send use actual RAC and ASC. Both maximum payloads reach the shore application and both oversized submissions fail. |
| `M20922VdeTerRacRetry.test` | Four insufficient searches end in a single no-access result. An authorized update enables a later legal opportunity in a separate run. |
| `M20922VdeTerMacOverride.test` | The matching override sets a one-burst quota while retaining the advertised interval. A foreign override leaves the result unchanged. After the maximum override lifetime, multiple actual short-data bursts in a frame confirm restoration of the bulletin quota. |
| `M20922VdeTerShortAckWindow.test` | ASM access ends at the bulletin slot boundary. AIS retains access during the bulletin and at both reply opportunities, while ASM is blocked. A wrong-peer #13 arrives at the first ASC opportunity and leaves the request pending. With expiry disabled, the matching peer's #13 at the final ASC opportunity completes it. Runs 4–6 bracket the socket deadline as described below. |
| `M20922VdeTerPriority.test` | Actual AIS prevents an overlapping fixed ASM transmission. ASM later uses its disjoint slot, and the same equipment completes a RAC transmission without overlap. |

In [runs 4–6](M20922VdeTerShortAckWindow.test), the ship's radio must
deliver both acknowledgments. The matching reply starts in slot 714 at
19.04 s. Link 17 takes 1,984 symbol periods at 76,800 symbols/s and the
signal travels 100 m. The probe checks the resulting reception time of
19.065833666897 s. A request expiring one picosecond earlier must complete
once with `VDE_EXPIRED`. Expiry at reception or one picosecond later
must produce one `VDE_SUCCESS` at reception. The tie checks ARDORA's
event ordering for a pending request.

The controlled tests cover the selected simplex request direction. The tier fixture checks classification at a known slot. The [selection fixture](M20922VdeTerRacSelection.test) uses an 18-hexslot
interval (108 physical slots) and disables data-channel reuse. In each
90-slot frame, lane zero offers random access at offsets 18, 24, 30, 36,
42 and 48. A request at slot 222 has eight starts before 330. Moving the
request to 223 removes one possible start.

| Request slot | Candidate counts in successive intervals | Required transmission interval | Observed slot at seed 0 |
|---|---|---|---|
| 222 | 8 | 222–329 | 300 |
| 223 | 7, 6, 6, 8 | 547–654 | 582 |

The second request needs all three retries allowed by M.2092-2 A4-4.21.
The fixture runs for 18 seconds to include the last possible start and
completion. The comparison accepts any eligible start in the indicated
interval. The exact random draw is incidental.

The extended `M20922VdesOwnEquipmentReception.test` passed all nine combinations of local and remote AIS, ASM and TER under both configured isolation policies in the allocation build. Actual shore TER bulletin RF provides the local TER stimulus.
