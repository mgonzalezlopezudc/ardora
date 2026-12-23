# V42 · Terrestrial slot reuse at frame activation

**Historical result at `899d3bb1`.** See the [current review](review7.md)
for the revised comparisons and the results after investigation. To
reproduce the results below, use that earlier revision.

**The first 68 ranks selected the expected radio slots. The last rank
triggered another draw.** The short message reached both recipients in
all 69 cases. The new strict comparison fails in debug and release because
it requires the first selection to lead directly to transmission.

V42 remains partially covered. The tests observe when the selection
draw occurs and when a vessel transmits. A candidate list prepared
early and revalidated at activation could produce the same observations.

## Which slots can be used?

ITU-R M.2092-2 Annex 4 §4.25 (PDF pages 98–99) permits reuse of free
data-channel slots for random access during the current frame. The
next frame's free data slots cannot join the candidate list until
that frame arrives and the slots are still free. Ordinary random access
channel (RAC) slots remain eligible across frame boundaries.

The [fixture](../../tests/protocol/vdes/M20922VdeTerAutonomousResourceReuse.test)
keeps the original seven runs with six requests each. Runs 7–75 each
submit one seven-byte broadcast one simulation tick before a decoded
assignment becomes active at 7.2 seconds. The sender's dedicated random
stream selects one zero-based rank per run. A separate
[observer](../../tests/protocol/vdes/VdeTerAutonomousTestSupport.h)
compares the draw with actual transmission, the assignment, the payload,
the sending application's completion time and both receivers.

The comparison uses Figure 28 (PDF page 92) for the upper-leg slot map
and §§4.21–4.21.1 for the 235-slot selection interval. A group of six
slots forms a hexslot. Lane zero carries RAC opportunities in odd
hexslots 3 through 13 of each 90-slot frame. Of the 70 data positions in
the first frame, 14 belong to the observed grant on lane 4. The seed-zero
fixture also omits offsets 1, 7 and 13. That leaves 53 reused data
positions and 16 ordinary RAC positions. The three omissions and
ascending order are local regression expectations derived from the
radio sweep. The standard does not prescribe that ordering or establish
why those three positions were absent.

| Rank | Expected offset from activation | Observed result |
|---|---:|---|
| 0 | 2 | First reused data position |
| 1 and 2 | 3 and 5 | Skip the granted position at 4 |
| 37 and 38 | 55 and 56 | Reproduce the earlier paired draws |
| 58 | 83 | Last reused data position in this frame |
| 59 | 108 | Ordinary RAC in the next frame |
| 67 | 222 | Penultimate RAC candidate |
| 68 | 234 | Second draw at 235, transmission at 251 |

## Why the last rank needs a separate comparison

The second draw selected rank 12 of 35. The radio sent the original
payload at offset 251. Section 4.21 allows retries when transmission
cannot proceed. A separate release trace showed no competing radio
burst at offset 234. Shortening the other transfer from 5,000 to
1,800 bytes still produced the retry. These controls do not establish
whether another eligibility condition blocked the transmission.
The evidence supports a timing discrepancy with the local prediction,
with medium severity and high confidence in the measured offsets.

The ordinary test accepts direct transmission at 234 or the observed
retry sequence. To reproduce the two expectations separately, run the
following from the repository root. The observed comparison passes.
The strict comparison fails on the missing direct-transmission marker.

```sh
for mode in debug release; do
    MODE=$mode audit/conformance-current/check-boundary V42-last --observed
    MODE=$mode audit/conformance-current/check-boundary V42-last ||
        echo "$mode direct transmission was not observed"
done
```

This black-box review used the fixtures and standards, starting at
`b9651b02`. Both build modes exercised all 12 fixtures using the shared
autonomous network or helper. The original cases retain 140 seconds of
simulation. The new single-request runs use 20 seconds to include the
retry and delivery, with no claim about later duplicates. Other results
in the [index](README.md) carry forward from previous replays.
