# AIS expiry and queued ASM transmissions

**Historical result at `899d3bb1`.** See the [current review](review7.md)
for the revised comparisons and the results after investigation. To
reproduce the results below, use that earlier revision.

**A02 and V18 remain partially covered.** The two stricter expectations
from the [24-item review](round24.md) now have five failing comparisons
per build. The fifth samples AIS one tick before a full slot has elapsed.
It narrows the same timing finding. The coverage count stays at 150 of
178 requirements.

This black-box follow-up starts from `74e9ffd8`. It uses the two standards,
test fixtures and public observations. No implementation source was
inspected or changed.

## A02 · When does the transmitted state change?

ITU-R M.1371-6 Annex 2 §3.1.1.3 (PDF page 20) requires the mobile to
stop synchronizing to a base when fewer than two reports from that base
remain in the preceding 40 seconds. In the [source-loss fixture](../../tests/protocol/ais/M13716AisSynchronizationSourceLoss.test),
expiry is 40 seconds after the first reception. Each run shifts that
reception relative to a Class A transmission. The observer matches the
transmission indication to a decoded radio frame by vessel identity,
start time and synchronization state.

| Run | Transmission relative to expiry | Advertised state in both builds |
|---|---|---|
| 5 | One tick before | 2, base direct |
| 9 | At expiry | 2 |
| 6 | One tick after | 2 |
| 7 | 10 ms after | 2 |
| 10 | One slot minus one tick after | 2 |
| 8 | One slot after | 3, no direct base |
| 11 | One slot plus one tick after | 3 |

Here one tick is 1 ps and one slot is 26.666666667 ms. The two
adjacent measurements are from separate runs. They bound the advertised
transition for this schedule. They do not time the source decision.
The radio packet was created at transmission start in all three
post-expiry diagnostics. The communication state could have been
chosen before that packet was created. To decide compliance, correlate
a timestamped source choice with the preparation of that specific report.

## V18 · Does the first message reserve the second?

ITU-R M.2092-2 Annex 3 §6.4 (PDF page 53) recommends using MITDMA
to allocate additional queued transmissions. Two distinct 65-byte
requests arrive at the socket at 59 seconds, before the first radio
transmission. Each message uses a single-slot opening and a two-slot
continuation. The [fixture](../../tests/protocol/vdes/M20922AsmMitdmaChain.test)
checks coded and uncoded traffic with one channel (runs 2–3) and two
channels (runs 12–13).

| Message | Opening slot | Continuation slot | Channel with ASM1 only | Channel with both enabled |
|---|---:|---:|---|---|
| First | 2250 | 2442 | ASM1 | ASM1 |
| Second | 2557 | 2624 | ASM1 | ASM2 |

The [observer](../../tests/protocol/vdes/AsmMitdmaTestSupport.h) checks
all three reservation fields in every burst against the next transmitted
slots, spans and frequencies. Table 20 (PDF pages 49–50) measures each
increment from the preceding reserved slot. A reservation for slot 2557
could therefore be visible as the second increment of the opening or
the first increment of the continuation. Neither occurred. The gap of
115 slots fits the ordinary 20–255 range. The single-channel result
rules out channel alternation as the sole explanation.

The first chain ended at 65.1725 s. The second began at approximately
68.1867 s, after three seconds of quiet for three occupied slots at low
load (§5.3.1). On two channels, the second message switched to ASM2
while each chain stayed on one frequency (§5.1). These observations
are consistent with independent chains. They do not show why the
scheduler chose them.

A temporary test mutation supplied a second increment of 115 and a
one-slot span to the comparison. It matched the actual next opening.
Changing only that increment to 116 failed the slot comparison in both
builds. This validates the comparison. A real announcement still needs
to be observed.

## Reproduction and verification

The six affected fixtures passed in debug and release. They comprise
the source-loss fixture and all five users of the MITDMA helper,
including periodic transmission, interruption, expiry and duty limits.
The other native and supplemental results in the [index](README.md)
come from the previous full replay.

From the repository root, the first invocation below requires the
observed behavior. The second requires state 3 or a queued reservation.
Each strict run must reach its extra stdout comparison before a missing
marker can be attributed to the protocol observation.

```sh
for mode in debug release; do
    for name in A02-tick A02-10ms A02-before-slot V18-uncoded V18-coded; do
        MODE=$mode audit/conformance-current/check-boundary "$name" --observed
        MODE=$mode audit/conformance-current/check-boundary "$name" ||
            echo "$mode $name strict comparison failed"
    done
done
```

All five observed-value controls passed per mode. The strict checks
failed at the requested marker. Both findings have medium severity
and high confidence in the measured outputs. Immediate state changes
at RF start and a specific cross-message reservation are stronger
expectations than the ordinary fixtures enforce.
