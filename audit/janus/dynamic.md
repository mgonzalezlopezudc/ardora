# JANUS dynamic-channel paired qualification

Adding dynamic clock tracking and weak integration recovered 457 of 640 signal recordings, compared with 308 for the previous recovery receiver. The new configuration recovered 149 additional frames and retained every previous exact match. Both rejected all 160 noise controls. At −21 dB the new configuration still missed 134 frames and returned four incorrect outputs.

| Direct-path SNR | Previous exact | New exact | New misses | New wrong |
|---|---:|---:|---:|---:|
| −21 dB | 8 | 22 | 134 | 4 |
| −18 dB | 61 | 115 | 43 | 2 |
| −12 dB | 135 | 160 | 0 | 0 |
| −6 dB | 104 | 160 | 0 | 0 |

All six incorrect outputs occurred on chat recordings. Three contained the expected baseline and incorrect cargo. The other three returned a different baseline, up from two with the previous configuration. The additional incorrect header occurred in Band C under smooth motion at −21 dB. These are raw decoder outputs. Application delivery and the effect of incorrect reservations were outside this test.

The [trial records](dynamic-trials.csv) and [cell summaries](dynamic-summary.csv) cover five bands, baseline and eight-character chat frames, four SNRs and five conditions. Four independent recordings per cell give 800 paired comparisons. The recording seeds were distinct from the development run and earlier qualification campaigns. The release library SHA-256 was `2fb22c3063a65b7550be475334df268f165a9526fbb6eada8317e8febf61b562`.

Each receiver uses `coherent`, `motionSearch` and `sparseChannel`. The second additionally enables `dynamicTracking` and `weakIntegration`. No condition, motion, echo or expected frame is passed to the receiver. The comparison measures the combined configuration, so any difference cannot be assigned to either new option alone.

The five conditions are direct, smooth motion, sinusoidal motion with echo, smooth motion with echo, and noise only. The echo is a single copy delayed 150 samples and scaled by 0.6, with the same motion as the direct path. Smooth motion uses a quadratic fractional rate whose mean over the nominal frame is +0.002 and whose rate changes throughout the frame. For normalized receiver time `u = t / L`, its source time is

`L * [1.002u + 0.003(u² − u) + 0.004((u − 0.5)³/3 + 1/24 − u/12)]`.

The sinusoidal case uses the prior campaign's one-cycle, 0.005 peak fractional rate excursion. The waveform selects each tone and its phase from source time, with the per-chip `j + 1` phase convention of `addJanusSamples`, rather than integrating samples across tone changes. Unit amplitude rectangular chips have nominal power 0.5. Independent Gaussian noise has variance `0.5 × 10^(−SNR/10)`. Echoes increase received signal power, so the stated SNR refers to the direct path. Onsets and noise are deterministic per-cell draws derived from the root seed, independent of batch scheduling. Noise controls have the same nominal duration as their frame cell.

The raw `trials.csv` records the expected and returned bytes, estimated onset and scale, hit count, and exact match, wrong output, miss, false alarm or rejection. `summary.csv` reports exact-match rates (false-alarm rates for noise), Wilson intervals, counts for every outcome and paired differences with a paired bootstrap interval. Its `reference` columns mean the previous configuration and `new` columns mean dynamic. With four observations per cell, those intervals are especially coarse. A wrong output includes any returned byte sequence that differs from the complete expected frame, including incomplete cargo. This is a bounded-recording test, not a continuous-stream false-alarm measurement. These particular synthetic trajectories and one static echo do not represent arbitrary motion, multipath, hardware, or field performance.

Run after building the release library, in a configured ARDORA environment, with a fresh output directory.

```sh
.agents/skills/ardora-simulation/scripts/with-ardora env OPENBLAS_NUM_THREADS=1 MODE=release \
  python3 audit/janus/dynamic.py --trials 4 --jobs 4 --batch-size 200 \
  --seed 20270104 --work out/janus-dynamic-replay
```

The output retains configuration, batch logs and native decisions as well as trial and summary CSV files. Sample exchange files are deleted after successful batches. Inspect failed batch logs and retain the output directory if a run fails. Do not pool incomplete results.
