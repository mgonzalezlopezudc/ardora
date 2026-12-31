# JANUS motion and echo recovery

**The recovery configuration decoded 630 of 960 complete frames, up from 487.**
It recovered 143 additional frames and lost none of the previous successes on
these inputs. Incorrect low-level decoder outputs increased from 41 to 49.
Of the 49, two contained incorrect baselines and 47 had the right baseline
but incorrect cargo. The previous configuration also returned two wrong
baselines. Both receivers rejected all 240 noise-only recordings.

| Per-sample SNR | Previous coherent receiver | Recovery receiver |
| --- | ---: | ---: |
| −21 dB | 18/320 | 35/320 |
| −18 dB | 150/320 | 275/320 |
| −12 dB | 319/320 | 320/320 |

The largest gains occurred at −18 dB. With a changing chip rate the
number of complete frames rose from 0 to 73 out of 80. With a half-chip
echo it rose from 7 to 58. At −21 dB the recovery receiver still missed or
misdecoded 285 of 320 frames.

The [trial records](recovery-trials.csv) and [cell summaries](recovery-summary.csv)
use 1,200 distinct recording seeds, separate from both earlier campaigns.
Each cell combines a band, a frame length, a channel and an SNR, with four
noise draws. Those four draws give limited precision. Only the noise draws
and onset changed between campaigns. The same channel families informed
development. In an earlier development run two multipath frames decoded
only with the previous receiver, so the absence of losses here should not
be generalized.

The [receiver settings](../../examples/janus/README.md#motion-and-echo-retries)
enable retries after the coherent decoder misses a frame or returns a chat
with incomplete or corrupt cargo. The comparison uses the [paired campaign](campaign.md)
with a different pair of receiver configurations.

## What the comparison measures

The previous configuration uses coherent processing, with confidence-weighted
equalization enabled only for the known multipath condition. The new
configuration uses the same settings on every input. It starts with coherent
processing and enables both retries without preselecting a channel from the
experiment label. These are combined configurations. Their difference cannot
be attributed entirely to either retry.

The echo estimator searches for the direct arrival within a quarter chip of
the pilot lock. It fits a second delayed copy after removing its correlation
with the first, then uses their signed gain ratio for causal cancellation.
The fitted amplitude must exceed 3.8 estimated standard deviations. This
screen is a heuristic because the delay search evaluates many correlated
candidates. A poor fit can amplify noise.

The motion estimator uses phase curvature over the 32 known pilot tones
to estimate initial acceleration. Over the next 144 chips it compares
possible durations and peak rate deviations. Adding both candidate tones
removes the need for known data bits when ranking the phase fit in groups
of twelve chips. A decoded chat header can fix the duration for a second
fit. That step matters most for long messages, where a small period error
inferred from the baseline can accumulate over the cargo.

Both models assume 300 samples per chip. Motion search covers one sinusoidal
cycle about the nominal rate and durations through 1,024 chips. The sparse
model fits a single static echo. The receiver tries the models independently.
This experiment measures bounded acquisition on synthetic inputs. It does
not measure continuous-stream false alarms, arbitrary trajectories, joint
motion and reflections, or acoustic hardware.

## Reproduction

Use release ARDORA and INET with the same prerequisites as the original
campaign. Run from the checkout root and choose a new output directory.

```sh
.agents/skills/ardora-simulation/scripts/with-ardora env OPENBLAS_NUM_THREADS=1 MODE=release \
  python3 audit/janus/campaign.py --recovery --trials 4 --jobs 4 --batch-size 300 \
  --seed 20270102 --work out/janus-recovery-replay
```

The release library SHA-256 was
`1b553aacb8fd1b0bab621f5f86dd627df5d90dfa0ab97c8ecec9d50876111820`.
