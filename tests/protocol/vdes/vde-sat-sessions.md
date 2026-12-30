# Assigned satellite data sessions

The satellite assigns an association on pair A. The endpoints latch the active board and the configured retry count. They recover the original endpoints from fragment headers and deliver one complete unsigned segment. Link ID 21 allows 73 fragment payload bytes after the 15-byte header and CRC-32. Link ID 25 allows 578 and reserves 90 slots. An application segment includes its four-byte unsigned segment header.

To enable addressed forwarding, set the satellite's `hasSatApp = true`,
`satApp.typename = "VdeSatSegmentRelay"` and
`satApp.destinations = "244001002 244001003"`. Each listed MMSI is a
direct route. The relay submits each reassembled addressed segment once.
Monitor `unroutedSegment` for missing routes and `downlinkResult` for
second-hop outcomes, including a busy destination. Short messages and
broadcasts are outside the relay service.

```mermaid
sequenceDiagram
    participant Ship
    participant Satellite
    Ship->>Satellite: #20 in RAC
    Satellite->>Ship: #12 in next ASC
    Ship->>Satellite: #30 through #32 in assigned DC
    Satellite->>Ship: #13 in next ASC, mask and optional renewal
    Satellite->>Ship: #11 in ASC
    Ship->>Satellite: #21 in RAC
    Satellite->>Ship: #12 and addressed DC fragment
    Ship->>Satellite: #29 in the mapped DSCH subchannel
```

| Fixture | Observed behavior |
|---|---|
| `M20922VdeSatRelay` | Selects one of two receiving ships, then an address without a route. The uplink succeeds in all three cases. Only a routed destination receives a second transfer. |
| `M20922VdeSatPeerIsolation` | Compares competing and legitimate grants with distinct or shared codes and equal or unequal propagation delays. |
| `M20922VdeSatRetryIndependent` | Keeps granting after the last retry and checks the ship’s current and historical loss reports on the peer radio. |
| `M20922VdeSatAllocation` | Interferes with four advertised #12 bursts. The waiting request fails once and a fresh request uses the fifth #20 and transfers its bytes. |
| `M20922VdeSatMacAccessClass` | Classes 1 and 2 distinguish actual #20 access from actual short-data access. |
| `M20922VdeSatAscContention` | Six separate ships solicit grants. A due short ACK occupies the first ASC opportunity, five disjoint grants follow, and the final requester retries. |
| `M20922VdeSatSbbTransition` | Replaces the active bulletin while the ship holds an uplink renewal. The old request is interrupted and new access succeeds on the remapped LC. |
| `M20922VdeSatUplinkSession` | Transfers lengths spanning one and multiple allocations and recovers a lost #30 after receiving later fragments. |
| [M20922VdeSatDownlinkAckHistory](#recovering-a-lost-fragment-from-acknowledgment-history) | Checks mask order on the wire and the fragment selected for each retry. |
| [M20922VdeSatDownlinkAckLimit](#consecutive-missed-downlink-acknowledgments) | Compares consecutive and separated losses of message 29 while several fragments remain. |
| `M20922VdeSatDownlinkSession` | Recovers a lost initial grant, a lost first fragment and a lost final #29. The ship sends no ACK for an unobserved grant. A continuing grant carries a scripted repeat of the delivered fragment. The ship acknowledges both the retained history and the repeat, delivers once, and accepts fresh bytes under the same ID after expiry. |
| `M20922VdeSatBroadcast` | A four-grant sequence broadcasts a 1,900-byte segment without #29. In separate runs, one ship misses either the final fragment or its grant, and only the other ship delivers the original bytes. The sender completes at the end of the final RF burst. The incomplete receiver schedules expiry at the ASC deadline following its last decoded grant. A scripted satellite then grants the same Session ID and sends a distinct 40-byte segment, which both ships deliver once without #29. No application expiry is supplied. |
| `M20922VdeSatRetry` | In each direction, RF interference corrupts the first fragment with the advertised retry count set to zero. The sender transmits that fragment once and reports one failure. The receiver delivers nothing. The retry-enabled downlink fixture recovers from the same first-fragment loss. |
| `M20922VdeSatFinalAckTimeout` | In each direction, one complete fragment reaches the application and the sender's receiver misses the actual final ACK. With one retry configured and no continuation, the sender reports one `VDE_NO_ACK` at the mapped deadline. A new request obtains a different session ID and delivers different bytes exactly once. |
| [M20922VdeSatUplinkAckHistory](#two-concurrent-uplink-sessions) | Checks independent 200-bit histories and fragment retries for two ships. |
| [M20922VdeSatUplinkAckRollover](#counting-the-200-allocated-bursts) | Checks zero, partial and complete recovery of 176 unconfirmed fragments as the remaining allocation changes. |
| `M20922VdeSatVisibilityLoss` | The satellite leaves line of sight during a transfer. The sender times out, then starts a fresh transfer when the satellite returns. |
| `M20922VdeSatModes` | Independent information-block limits, fragment capacities, and symbol durations for the fixed uplink and downlink modes. |

The broadcast fixture checks all three seed-0 cases. The incomplete
receiver's ASC deadlines are 143.999673589522 s after loss of the final
fragment and 124.799673589522 s after loss of the final grant, measured
from the start of the simulation. The scripted grant and delivery check
reuse on the receiving ships.

The five selected test files passed on the `21df08015f` model with the
updated fixtures and existing debug and release libraries. From the
repository root, run the following command once with `mode=debug` and
once with `mode=release`. The broadcast trace is in
`tests/protocol/vdes/work/M20922VdeSatBroadcast/test.out`.

```sh
opp_run_protocol_tests --load . -p inet --no-build -m "$mode" \
  -w '^tests/protocol/vdes$' \
  -f 'M20922VdeSat(Broadcast|DownlinkSession|UplinkSession|Retry|FinalAckTimeout)\.test$' \
  --keep-output all
```

The final ACK timeout fixture passed both seed-0 directions in release. The uplink grant contains fewer than 200 positions, and the zero-renewal #13 is lost. The ship times out at the end of the last ASC response opportunity plus the arrival margin, at 103.199673589522 s. The addressed satellite sender times out at the final #29 transmission end plus the margin, at 95.468578351427 s. No application expiry was supplied. Each direction subsequently grants and completes one new transfer without stale fragment RF.

## Recovering a lost fragment from acknowledgment history

[M20922VdeSatDownlinkAckHistory](M20922VdeSatDownlinkAckHistory.test)
uses a six-fragment downlink on logical channel 3. M.2092-2 Table 80
places the oldest mask first in message 29. Each subframe here has one
burst, so the low bit distinguishes reception (`FE`) from loss (`FF`).
The test checks the wire bytes at offsets 7–9 and the decoded masks for
every subframe since the grant, up to three at a time. Earlier masks
are skipped. The seven unused bits set to one are a regression check
for this profile. Table 80 supplies the meaning of the allocated bit.

For example, case 2 loses the second burst, carrying fragment 1. The
ship sends replies 2 and 3 while the satellite receiver is disabled.
Reply 4 is the first to reach the satellite with information about
that loss. Its oldest mask still identifies the missed burst.

| Reply | Mask 0 | Mask 1 | Mask 2 | Next fragment sent |
|---|---|---|---|---|
| 2 | Before grant | FE | FF | 2 |
| 3 | FE | FF | FE | 3 |
| 4 | FF | FE | FE | 1 again |
| 5 | FE | FE | FE | 4 |

The test watches all transmissions through 285 s. Burst and reply numbers
start at 1. Fragment indices start at 0. N is the MAC retry limit.

| Case | N | Bursts lost at ship | Replies lost at satellite | Expected outcome |
|---|---|---|---|---|
| 0 | 3 | 2 | None | Mask 2 prompts retry in burst 3 |
| 1 | 3 | 2 | 2 | Mask 1 prompts retry in burst 4 |
| 2 | 3 | 2 | 2, 3 | Mask 0 prompts retry in burst 5 |
| 3 | 3 | 2, 4 | 2, 3 | Reply 4 reports two losses. Fragments 1 and 3 repeat in that order. |
| 4 | 2 | 2, 3 | None | Second retry succeeds |
| 5 | 2 | 2, 3, 4 | None | Two retries fail. No delivery or third retry. |
| 6 | 3 | 2, 3, 4 | None | Third retry succeeds |

Cases 5 and 6 isolate the retry limit. The original transmission does
not count against N. In case 5 the test allows a final empty grant
and checks its mask if present. A missing burst alone cannot identify
which fragment the ship wanted to recover. The test establishes the
sender's retry count. It leaves the receiver's request limit and
isolation across simultaneous data channels open.

## Consecutive missed downlink acknowledgments

[M20922VdeSatDownlinkAckLimit](M20922VdeSatDownlinkAckLimit.test)
checks M.2092-2 A5-3.11. The satellite must continue with the next
fragment after a missing acknowledgment and stop on the Nth consecutive
miss. MAC field 10 sets N. The test switches the satellite receiver off
only during selected arrivals of message 29. The ship still transmits
its acknowledgments, so the test can check their timing and masks.

| Case | N | Missed ACKs, counting from 1 | Expected outcome |
|---|---:|---|---|
| 0 | 2 | 1 | All six fragments delivered once |
| 1 | 2 | 1, 2 | Stop after two fragments at 114.668578351427 s |
| 2 | 3 | 1, 2 | All six fragments delivered once |
| 3 | 3 | 1, 2, 3 | Stop after three fragments at 136.268578351427 s |
| 4 | 3 | 1, 2, 4, 5 | ACK 3 resets the count. All six fragments arrive. |

Cases 1 and 2 differ only in N. The 3,000-byte segment plus four header
bytes needs six Link ID 25 bursts of up to 578 bytes each. The fixture
checks one grant and one new fragment per subframe on logical channel 3.
It watches for additional transmissions through 235 s. The satellite
issues grants one subframe at a time, so the test establishes that it
stops issuing grants with data still pending. It does not exercise a
previously issued grant covering later subframes.

With seed 0, the first allocation starts at relative slot 3060 less
the 2 ms downlink lead. Figure 52 and A5-3.8 place data 120 slots after
the control slot and the ACK 515 slots after it. The timeout adds the
Link ID 20 airtime (263/2100 s) and the model's 3,000 km propagation
allowance to the scheduled ACK start. These absolute times depend on the
fixture. The consecutive-miss rule comes from the standard.

## Two concurrent uplink sessions

[M20922VdeSatUplinkAckHistory](M20922VdeSatUplinkAckHistory.test)
checks M.2092-2 A5-3.12 and Table 82. The satellite grants Link ID 21
to both ships. Each burst holds up to 73 bytes. The two segments have
different lengths and byte patterns. Each has a four-byte header.

| Ship | Logical channel | Allocated bursts per subframe | Application bytes | Fragment selected for loss |
|---|---:|---:|---:|---:|
| 244001001 | 7 | 30 | 170 | 1 of indices 0–2 |
| 244001002 | 6 | 90 | 240 | 2 of indices 0–3 |

Message 13 carries the ship and session identifiers and 200 bits ordered
oldest first. Zero means received. An unused allocation occupies a bit
just as a lost burst does. In case 1 the first reply for channel 7 has
zeros at positions 170 and 172, counting from zero. The second reply
moves those zeros to 140 and 142 and adds 170 for the successful retry.
On channel 6 the corresponding positions change from 110, 111 and 113
to 20, 21, 23 and 110. The fixture requires one at every other position. Table 82 specifies
ones before allocation. The treatment of allocated but idle positions
is a profile expectation. These runs lose data bursts while keeping
message 13 available. The rollover cases below exercise lost replies.

The fixture switches off the satellite receiver for the selected arrivals.
The loss count includes the original. The retry limit N excludes it.

| Case | N | Channel 7 losses | Channel 6 losses | Channel 7 result |
|---|---:|---:|---:|---|
| 0 | 2 | 0 | 0 | Original succeeds |
| 1 | 2 | 1 | 1 | First retry succeeds |
| 2 | 2 | 2 | 1 | Second retry succeeds |
| 3 | 2 | 3 | 1 | No third retry, no delivery, VDE_NO_ACK |
| 4 | 3 | 3 | 1 | Third retry succeeds |

Channel 6 completes once in every case. The test checks each grant, burst
time, fragment index, retry payload and reply window through 235 s.
A nonzero renewal accompanies every pending retry. The last reply has
zero renewal even when the last burst is missing. This distinguishes a
record of loss from authorization to continue. The fixture keeps the
link ID fixed and delivers every acknowledgment.

## Counting the 200 allocated bursts

[M20922VdeSatUplinkAckRollover](M20922VdeSatUplinkAckRollover.test)
checks M.2092-2 A5-3.12 and Table 82. The segment and header occupy
15,004 bytes, requiring 206 fragments. The first acknowledgment confirms
indices 0–29. Each renewed subframe on logical channel 7 supplies 30
Link ID 21 burst positions. The remaining originals occupy positions
1–176. The ship stays silent for the next 24 positions, counting them
toward the 200-burst limit. Retransmission starts at position 201 if
the grant still permits it.

| Case | Renewal in subframes | Positions | Retry indices | Total fragment transmissions | Ship result |
|---|---:|---:|---|---:|---|
| 0 | 7 | 210 | 30–39 | 216 | Success |
| 1 | 7 | 210 | 30–39 | 216 | No ACK |
| 2 | 6 | 180 | None | 206 | No ACK |
| 3 | 12 | 360 | 30–189 | 366 | No ACK |
| 4 | 13 | 390 | 30–205 | 382 | No ACK |

In cases 0 and 1 the satellite renews seven subframes. The fixture
occupies the intervening control opportunities. The final acknowledgment
covers renewed positions 11–210. It marks exactly the 24 idle positions
as missing and renews zero subframes. Case 1 disables the ship receiver
during that reply. The test watches both cases through 325 s.

Cases 2–4 exercise the ship with a scripted renewal. The fixture disables
the ship receiver during each satellite reply. One control opportunity
after the first reply, it transmits a copy with only the renewal count
and checksum changed. The satellite continues its own schedule and
delivers the original payload once. These runs establish the ship's
response to an extended allocation. They do not establish that the
satellite would issue such a grant.

Case 4 leaves 190 positions after the threshold. Only 176 fragments
remain unconfirmed. Their retries occupy positions 201–376. No further
fragment leaves during positions 377–390 or through the observation at
445 s. The ship still reports `VDE_NO_ACK` because no later reply reached it.

The probe derives transmission times from the observed grant and
Figure 52. Logical channel 7 starts at offsets 570, 1290 and 2010 within
each 2,250-slot minute. Each retry must match the original session,
message type, index, length and bytes. For every timeout the probe adds
Link ID 32 airtime and the maximum arrival margin to the last available
reply opportunity following the renewed allocation.
