# ASM startup identities and the load window

**The station keeps two senders’ messages separate during startup and
counts only the part of a three-slot burst inside the load window.**
V11 remains partial because the receiver could discard its source records
as soon as reassembly finishes. V13 remains covered within the tested
profile. The overall count stays at 150 of 178.

This test-only follow-up starts at `3740d430` and uses ITU-R M.2092-2
Annex 3. The [access helper](../../tests/protocol/vdes/AsmAccessTestSupport.h)
checks received frames, presentation-interface deliveries and actual
radio timing. Its exception checks run in debug and release.

## V11 · Which opening belongs to each continuation?

Section 4.5.7.6 (PDF pages 47–48) recommends learning participating
stations and slot assignments during the first minute. The original
[entry runs](../../tests/protocol/vdes/M20922AsmNetworkEntry.test)
check when transmission begins and whether it avoids reserved slots.
A slot map alone could pass those comparisons.

In runs 4–6, senders A and B have different source IDs but share session
1 and application identifier 0x3711. They send single-slot openings at
slots 2140 and 2142. Each reserves a three-slot continuation. Both
openings and continuations fit in the startup frame, following §4.5.7.2
and Table 27. The two payloads have different bit patterns in both parts.

| Run | Slot 2200 | Slot 2203 | Required deliveries before first local transmission |
|---|---|---|---|
| 4 | A | B | A then B |
| 5 | B | A | B then A |
| 6 | Unmatched source C | B | B alone |

In run 6 only the first continuation’s source ID changes from run 4.
The test requires that it reaches the radio interface. Losing that frame
cannot explain the missing delivery. The receiver must still deliver
B in slot 2205. The comparison checks all 1,520 payload bits for each
delivery and requires the first local broadcast in slot 2250.

These checks distinguish source-aware reassembly from pairing solely
by session, slot or arrival order. A later decision using a learned
identity after reassembly would provide stronger evidence of a directory.
The entry clause does not prescribe cancellation of an existing
reservation whenever the same sender issues a new one.

An exploratory setup placed the openings and continuations in different
frames. The receiver heard all four blocks but delivered neither message
when the continuations began at slots 2260 and 2263. Section 4.5.7.2
describes finite chaining within a single frame. The coverage assessment
therefore uses the same-frame runs above.

## V13 · How much of a boundary burst counts?

Sections 5.3 and 5.3.1 (PDF pages 51–52) define a 2,250-slot window per
channel and the quiet-time multiplier. In [load runs 6 and 7](../../tests/protocol/vdes/M20922AsmLoadWindow.test)
the receiver starts with a continuation occupying slots 0, 1 and 2.
It need not have received the opening to detect the occupied slots.
At the first local transmission’s end, the measured window spans
slots 1 through 2250. Only slots 1 and 2 of the continuation remain.

| Run | Later slots detected on ASM1 | Total inside window | Required quiet time |
|---|---:|---:|---:|
| 6 | 222 | 224 | 1 second |
| 7 | 223 | 225 | 2 seconds |

Counting the entire burst would put run 6 at the 10% threshold.
Dropping the burst or counting just one packet would leave run 7 below
it. The observer separately checks all three occupied slots, the window
start, the independent ASM2 count and the next radio transmission within
one slot of the expected deadline.

## Verification scope

The entry fixture selects seven runs and the load fixture selects eight.
All 13 fixtures including the shared access helper directly or through
the MITDMA helper were replayed in both modes. The [fixture index](tests.csv)
retains earlier results for unaffected paths.
