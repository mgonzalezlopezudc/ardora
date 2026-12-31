# ASM broadcast service and autonomous access

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [M.2092-2 statements](../../../doc/project/evidence/standard/itu/r-m2092-2/catalog.md), [VDES implementation plan](../../../plan/done/vdes.md)

C3 binds an ASM socket to the broadcast MAC, then uses local radio observations and the UTC slot grid to schedule RF. A queued request gets one terminal outcome. Successful transmission is reported at local RF completion. The receiving MAC rejects corrupt frames before delivering application data.

| Test | Production path and assertion |
| --- | --- |
| [M20922AsmBroadcastDelivery.test](M20922AsmBroadcastDelivery.test) | Check Message 2 and encapsulated AIS reception. Verify seven inner message types, immediate presentation output, relay identity and clearing of communication state. |
| [M20922AsmRatdma.test](M20922AsmRatdma.test) | Give the production access procedure seven candidates in one interval and eight in the next. Check a decline followed by exact-equality acceptance, last-candidate refusal, and invalidation with and without a replacement. Runs 4–15 bracket 12.5% and 23.4375% with draws just below, equal to and just above each threshold, both with and without candidate replacement. Verify the actual RF slot in each case. |
| [M20922AsmChannelSelection.test](M20922AsmChannelSelection.test) | Submit successive observations with both channels clear, then remove availability from the next preferred channel. Observe alternation and fallback after a full selection interval. |
| [M20922AsmQuietTime.test](M20922AsmQuietTime.test) | Inject detectable bursts around the load thresholds, including one with a corrupted CRC. Check the quiet deadline from actual RF end and exclude below-threshold and wrong-band bursts. With one channel enabled, submit 51 ordinary broadcasts and verify the rolling allowance with actual RF. |
| [M20922AsmLoadWindow.test](M20922AsmLoadWindow.test) | Measure the rolling 2,250-slot window and compare the waits after ASM1 and ASM2 independently. |
| [M20922AsmNetworkEntry.test](M20922AsmNetworkEntry.test) | Inject a real frame during startup, queue broadcasts and expire one. Check reception below 60 seconds and wait for startup before the queued send. |
| [M20922AsmQueueLifecycle.test](M20922AsmQueueLifecycle.test) | Submit requests before startup completes. Expire one and stop the station with the others queued. Restart and bind again. Check a fresh receive-only period and priority/FIFO order of the new requests. Match one terminal result per submitted request. |

### Which channel determines the wait?

After a single-slot broadcast, the quiet time depends on the channel
just used. Under M.2092-2 Annex 3 §5.3.1, Table 21, the wait doubles
when the receiver detects 225 occupied slots in the previous 2,250.
A pair of broadcasts on ASM1 and ASM2 therefore reveals only the wait
after ASM1. A third broadcast on ASM1 makes the second wait observable.

Runs 8–11 place the same train of slot-aligned bursts on one channel
at a time. The probe counts detections again at each transmission end
and matches the next departure to the first slot after the deadline.
The fixture forces the access draw to zero. Other draws can delay access
beyond this minimum.

| Run | Detected slots on ASM1 | Detected slots on ASM2 | Wait after ASM1 | Wait after ASM2 |
|---|---:|---:|---:|---:|
| 8 | 224 | 0 | 1 s | 1 s |
| 9 | 225 | 0 | 2 s | 1 s |
| 10 | 0 | 224 | 1 s | 1 s |
| 11 | 0 | 225 | 1 s | 2 s |

Runs 0–7 retain the off-grid controls. At 37.5 slots per second, the
ASM2 marker at 39.1 s starts a quarter of the way through slot 1466.
Its 248 symbols at 9,600 symbols per second extend into slot 1467,
so both slots count. The weak ASM1 burst at 39 s also crosses a
boundary, but neither occupied slot should register at the receiver.

### Broadcast sequence

```mermaid
sequenceDiagram
  participant App as ASM socket
  participant Mac as ASM MAC
  participant Radio as VDES radio
  App->>Mac: Submit broadcast
  Note over Mac: Listen for 60 s and build local observations
  Mac->>Mac: Select channel and build 235-slot interval
  Mac->>Mac: Evaluate RATDMA probability at candidate time
  Mac->>Radio: Send admitted frame
  Radio-->>Mac: Actual RF end
  Mac-->>App: Terminal local result
  Note over Mac: Wait for quiet time before the next selection interval
```

In the scripted availability fixture the probe changes the availability predicate and draws. Normal access takes candidates from locally observed RF, and the fixture still uses the production scheduler, transmitter and receiver. C2 has only scripted PHY access and has no socket or access scheduler.

The fresh debug library built on OMNeT++ 6.5.0. All nine VDES protocol test files passed with `opp_run_protocol_tests --load . -p inet -m debug --no-build -w '^tests/protocol/vdes$'`. The quiet-time fixture uses the configured load repetitions, and the lifecycle fixture restarts the station with a queue pending. The local artifacts are `asm-access-app-build-65.log` and `asm-access-protocol-65-ratdma.log` under `~/workspace/.codex-artifacts/inet-vdes-implementation/`.


## Automatic repetition and presentation

Set `aisRelayModule` on the ASM MAC to the local AIS reporting module
(for example, `^.reporting` on a VDES vessel). Its default empty value
keeps repetition disabled. An eligible received AIS payload that fits
in one Message 0 is queued through the regular access procedure. The
outer source identifies the repeater. The original source remains in
the AIS payload. For Message 26 the relay clears the selector and
communication state.

Upon reception the MAC emits `encapsulatedVdm` with a checksummed
AIVDM sentence. Channels A and B represent ASM 1 and ASM 2. A bound
socket receives the logical AIS payload at the same simulation time.
The socket's local Message 0 submission API still constructs Message 8.

Run 8 keeps the relay disabled. Run 12 repeats two real AIS receptions
without local socket submissions and compares the resulting sentences.
The external repeater cases deliver Messages 6, 8, 12, 14, 21, 25 and
26 to both stations and check that neither station transmits a reply.
