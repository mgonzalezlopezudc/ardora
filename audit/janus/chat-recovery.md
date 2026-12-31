# Weak v4 chat reception

Enabling `sampleChatRecovery` increased exact chat frames from **270 to 282 of 360**. It recovered eight misses and corrected four wrong outputs. All earlier exact frames remained exact. Both configurations rejected all 120 noise-only controls. The new decoder still returned two incorrect baselines and one incorrect cargo at −21 dB.

| Direct-path SNR per sample | Previous exact | Recovery exact | Recovery misses | Recovery wrong |
|---|---:|---:|---:|---:|
| −21 dB | 20 | 25 | 62 | 3 |
| −18 dB | 70 | 77 | 13 | 0 |
| −12 dB | 90 | 90 | 0 | 0 |
| −6 dB | 90 | 90 | 0 | 0 |

## How recovery works

In v4 chat the convolutional encoder ends on the final byte of the cargo CRC. A weak final tone pair can favor a different last bit even when the text decoded correctly. The receiver already retains the best path to each possible end state. After a CRC failure, it considers up to seven more of these paths, each within one mean absolute soft metric of the winning distance. A path tied across the list boundary or with ambiguous predecessors is ineligible.

Only one alternative may have a matching CRC, nonempty ASCII text and valid zero padding. If none qualifies or more than one does, the original output stands. The receiver also preserves the original result when its coding distance is zero, including a cleanly encoded packet with an invalid CRC. This search does not apply to the baseline, other applications or v3 framing. The MAC still verifies the received frame.

The extra checks can admit an accidental CRC match. The noise controls test the complete receiver and rarely reach cargo decoding. They cannot establish a false acceptance rate conditional on a correct baseline and corrupted cargo. The feature remains off by default.

A [separate decoder control](ChatNoise.test) assumed a correct header for a one-character chat, then supplied 64 independent standard Gaussian soft metrics per trial with no cargo signal. Out of 20,000 draws the ordinary decoder accepted one nonempty ASCII character with a matching CRC. Recovery retained it and accepted one more. Both are false accepts. These few events show a possible cost of the extra search, with too little evidence to estimate a rate ratio. Actual demodulated metrics may be correlated. This control bypasses preamble detection and header decoding.

## Reproduction and limits

The [trials](chat-recovery-trials.csv) and [cell summaries](chat-recovery-summary.csv) compare identical recordings with and without the option. Both receivers use the expanded settings from the [multiple-echo experiment](enhanced.md). The five grids, four SNRs, direct path, two signed echoes, smooth motion with echoes and noise controls follow that experiment. This comparison uses fresh seeds and three chat lengths of 1, 8 and 24 characters. Two recordings per cell give 480 pairs. The results count raw decoder bytes before application screening. The small cells and synthetic waveforms limit generalization.

Build in release mode and run from the project root using a fresh directory. The tested library SHA-256 was `e36ae03d56dbb6a27ccb95bc8f0d65a11648ad2be0d3492c01d55d2bb82541e1`.

```sh
.agents/skills/ardora-simulation/scripts/with-ardora env OPENBLAS_NUM_THREADS=1 MODE=release \
  python3 audit/janus/dynamic.py --chat --trials 2 --jobs 4 --batch-size 120 \
  --seed 20270106 --work out/janus-chat-recovery-repeat
.agents/skills/ardora-simulation/scripts/with-ardora env MODE=release \
  JANUS_CHAT_NOISE_REPORT="$PWD/out/janus-chat-noise-repeat.csv" \
  tests/run-test audit/janus/ChatNoise.test
```
