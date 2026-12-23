# ASM addressed, geographic and repeat delivery

The sender's addressed ID allocation is per peer and channel and serves both Message 3 and Message 4. Message 3 advertises one ACK return in its last one to three data bursts. Message 4 uses one ordinary RATDMA reply search on the channel on which it arrived. Both reply paths use Message 5 in Link ID 5. The scheduled reply must match the sender's reserved opportunity. An individual reply must match the peer, channel and session and arrive within the sender's 16-second response window.

```mermaid
sequenceDiagram
    participant Sender
    participant Receiver
    Sender->>Receiver: Message 3 data, selected ACK return
    Receiver->>Sender: Message 5 at return, NACK mask
    Sender->>Receiver: Retry block 0 and unconfirmed blocks
    Receiver->>Sender: Same-channel response for the retry
```

In the scheduled path, receiver state extends through the original attempt's fourth UTC frame. Each ACK describes its attempt. The sender retains confirmations from earlier attempts and checks the whole retry against the separate 22-slot rolling allowance. An individual retry follows an unfulfilled ACK window and can deliver a duplicate indication. A scheduled broadcast with a repeat sends a second full chain on the same channel and session and delivers the assembled payload once. The receiver can assemble bytes from either pass.

Message 6 positions are signed tenths of arcminutes with inclusive bounds. A western longitude greater than the eastern longitude defines a rectangle crossing the antimeridian. The geographic predicate queries the motion provider at reception. By default the local AIS reporting module supplies the position.

| Fixture | Observed behavior |
|---|---|
| `M20922AsmAddressedDelivery.test` | Runs 0 and 1 select ASM 1 and ASM 2 respectively. Each individual ACK must return on the data channel with reversed endpoints and matching session, including the first ACK erased at the sender. The scheduled ACK completes only the scheduled request. |
| `M20922AsmRetransmission.test` | One- and two-block selective retransmissions, cumulative confirmations, a repeated NACK, the actual reserved ACK return, and terminal failure after loss of a scheduled ACK. |
| `M20922AsmRetryAllowance.test` | Six cases exercise individual and cumulative retry demand on ASM 1. See the slot accounting below. |
| `M20922AsmScheduledMessages.test` | Both passes keep the same session and channel. One receiver reconstructs missing bytes from the repeat. Another first receives data on the repeat. |
| `M20922AsmGeographicalMulticast.test` | Inside, outside and inclusive-boundary reception for a local rectangle, with a second scenario crossing the antimeridian. |
| `AsmMotionProvider.test` | Station 1 is physically outside but reports the eastern boundary and receives the message. Station 3 stays physically inside. It receives nothing with unavailable coordinates and receives the exact payload when its provider reports the eastern boundary. Station 2 uses the default provider inside the rectangle. |
| `M20922AsmFrameEncoding.test` | Two independent Message 5 vectors use the A3-8 identifiers, quality and session. The first acknowledges every block. The second reports blocks 0, 2 and 14 missing with mask `0x4005`. |

Receiver history rollover with ID wrap, stale ACK injection and simultaneous saturation of both allowance counters remain open fixture variants.

## Selective retry sequences

The [retransmission fixture](M20922AsmRetransmission.test) observes the
three original blocks 0, 1 and 2 at the radio medium. Each mask bit
identifies a missing block. The test checks the session, channel, block
identifier, remaining count and retransmit flag on every burst. It also
checks each advertised acknowledgment slot against the actual reply.

| Run | Reply masks in order | Retry blocks in order | Sender result |
|---|---|---|---|
| 0 | 1, 0 | 0 | Success |
| 1 | 5, 4, 0 | First 0 and 2, then 0 and 2 again | Success |
| 2 | 0, lost at the sender | None | No acknowledgment |

Mask 4 requests only block 2. M.2092-2 A3-6.5.2 still requires block 0 in
that attempt. All three scenarios must deliver the original payload once.

## Rolling retry allowance

The [allowance fixture](M20922AsmRetryAllowance.test) derives the retry cost
from the original RF durations. At 9,600 symbols per second, 248, 504 and
760 symbols occupy one, two and three slots respectively. The receiver
keeps block 7 in the single-session runs and block 3 in each session of
runs 3 and 4. The test sums all missing blocks, including block 0, and checks
the actual retry durations against that demand.

| Run | Seed | Payload bytes | Retry slots requested | Expected observation |
|---|---:|---|---|---|
| 0 | 0 | 1,400 | 25 | No retry and no delivery |
| 1 | 1 | 1,260 | 22 | Complete retry and one delivery |
| 2 | 1 | 1,280 | 23 | No retry and no delivery |
| 3 | 0 | 600 and 690 | 10 + 12 | Both retries start within one rolling minute |
| 4 | 0 | 600 and 780 | 10 + 13 | Second retry waits until the oldest slot leaves the window |
| 5 | 0 | 1,260 | 22 | Retry starts at slot 4253 and completes before slot 4500 |

In runs 3 and 4 the first retry starts at absolute slot 3349. The next
request receives its negative acknowledgment at 4498. The second retry
starts at 4985 for 12 slots and at 5599 for 13 slots. The latter is exactly
2,250 slots after the first start. The limit in A3-6.5.2 forbids starting
while the sum would exceed 22. Immediate transmission once capacity
returns is specific to this fixture's deterministic access and seed.

**Frame boundary regression.** Run 5 repeats run 1 with seed 0. Before the
fix, retry block 0 advertised slots 4294, 4350 and 4393. At 4294 the sender
needed to select a fourth continuation (A3-6.4.1). Only slots 4413–4419
could accommodate the remaining data and ACK before slot 4500. Those seven
starts fell short of the eight candidates recommended in A3-4.5.3, so the
sender interrupted an otherwise uncontested retry.

The planner now leaves space for eight starts at each later selection.
With a minimum increment of 20, the eighth possible start is 27 slots
after the preceding start. This allowance for future choices does not
change the minimum increment. Other traffic can still make a slot unavailable.

Run 5 checks the start at 4253 so that deferring the whole retry to the
next minute would fail. The probe compares advertised increments and spans
with the actual bursts and checks the ACK and single delivery. The observed
ACK arrived in slot 4492. The exact slots depend on the fixture and seed.
