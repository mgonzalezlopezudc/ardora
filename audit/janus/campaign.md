# Paired native JANUS campaign

**With fresh noise seeds the coherent configuration recovered 247 of 480 complete frames, compared with 162 for the default receiver.** It also returned more incorrect byte sequences, 22 versus six. Of the 22, 21 had a correct baseline and corrupted cargo. One had an incorrect baseline with a valid CRC. Neither receiver returned bytes on the 120 noise-only controls. Higher recovery therefore comes with a stronger need to check cargo before accepting it.

## Fresh-seed comparison

The [holdout trials](campaign-holdout-trials.csv) and [cell summaries](campaign-holdout-summary.csv) use the same release library, grids, frames and channel models as the development run. Only the random draws changed. All 1,200 trial seeds across the two campaigns were distinct. The coherent configuration gained 86 frames and lost one moving baseline at −18 dB.

| Per-sample SNR | Default | Coherent |
| --- | ---: | ---: |
| −21 dB | 0/160 | 8/160 |
| −18 dB | 4/160 | 79/160 |
| −12 dB | 158/160 | 160/160 |

At −18 dB, coherent reception recovered 37 of 40 stationary frames and 36 of 40 with a continuous tone. It recovered only six with an echo and none with a changing rate. These trials test sensitivity to random draws within the same synthetic channel models. Generalization to other environments remains open.

## Development recordings

The coherent configuration recovered 244 of 480 complete frames. The default receiver recovered 163. Of the 480 pairs, 82 succeeded only with coherent processing and one succeeded only with the default receiver. That loss was a Band B baseline with a half-chip echo at −18 dB, seed 2734881643. Neither receiver returned bytes on the 120 noise-only controls.

Each entry below counts exact recoveries from 40 recordings, with the default count first and the coherent configuration second. Each group combines five bands, four frame lengths and two seeds.

| Channel | −21 dB | −18 dB | −12 dB |
| --- | ---: | ---: | ---: |
| Stationary | 0 → 6 | 3 → 35 | 40 → 40 |
| Changing rate | 0 → 0 | 0 → 0 | 40 → 40 |
| Half-chip echo | 0 → 0 | 1 → 8 | 37 → 39 |
| Continuous tone | 0 → 2 | 2 → 34 | 40 → 40 |

Most gains came from stationary signals at −18 dB. Changing rate still defeated both receivers at −18 and −21 dB. In the [individual trials](campaign-trials.csv), the coherent configuration also returned 17 incorrect results. Sixteen had the correct baseline and corrupted cargo, and one contained a wrong baseline with a valid CRC. The default receiver returned 16 incorrect results, including four wrong baselines. These are low-level decoder outputs before application validation. The [autonomous comparison](matrix.md#coherent-acquisition-and-pilot-validation) measures deliveries separately.

The [cell summaries](campaign-summary.csv) and trials were produced with the first command below and the release library with SHA-256 `c6043bda5e2e692e9281eb398b010bb7a2a4669141ab7384bb310008db51c08b`. The two seeds per cell give limited precision. These recordings informed the tracking fallback and its equalized retry, so the results describe development data. The fresh-seed run above followed the last receiver change.

## Reproduction and interpretation

`campaign.py` compares the default native receiver with coherent acquisition and demodulation plus adaptive processing. In the multipath condition the latter also enables equalization and reliability-weighted channel tracking. These are combined receiver configurations. The comparison does not isolate the effect of any one option. Both receivers process the same bounded recording through `receiveJanusSamples`, with a search limited to the first four chips and automatic chat-length inference. False-alarm counts cover bounded recordings only.

Build ARDORA and INET in release mode, load their environments and run the following command at the checkout root with NumPy and SciPy installed.

```sh
MODE=release python3 audit/janus/campaign.py --trials 2 --jobs 2 --batch-size 150 --seed 20261231 --work out/janus-campaign-replay
MODE=release python3 audit/janus/campaign.py --trials 2 --jobs 4 --batch-size 150 --seed 20270101 --work out/janus-campaign-replay-holdout
```

The output directory must be fresh. The default has 600 independent recordings and 1,200 receiver evaluations. Increase `--trials` for useful precision, and adjust `--jobs` to available CPU and memory. Each batch builds a fixture via `tests/run-test`, so large numbers of tiny batches incur overhead. Worker logs and decisions remain in each batch directory. The generated sample files are removed after successful processing. A failed batch leaves its log and input for diagnosis. Trial seeds are derived from the master seed and the cell and trial indices, so changing worker count or batch size does not change recordings or results. `config.json` records settings and exact frames. The release library must contain the coherent and channel-tracking options.

The Cartesian design covers five published grids A–E, per-sample SNR −21, −18 and −12 dB, a baseline frame and 011-02 chat texts of 1, 8 and 24 ASCII bytes. Each is tested with a direct stationary signal, ±0.5% sinusoidal rate variation over one frame, a 0.6-amplitude echo delayed 150 samples, a continuous equal-peak-amplitude tone at grid bin 13, and a noise-only control. Noise is independent Gaussian with variance `0.5 * 10^(-SNR/10)`, referenced to the direct unit-peak signal's mean-square power. Echo and interference power are not included in that SNR. The grid sample rate is 300 times the tone spacing, so 150 samples is half a chip in each band. Onset is 300–349 samples. The noise control has the same recording length and noise variance as its corresponding frame cell. The independent Python encoder constructs CRC-bearing frames and tones. These synthetic recordings do not establish channel or hardware realism.

`trials.csv` preserves both expected and returned bytes in hexadecimal. A match requires every byte to agree. An empty return is a miss, and another nonempty return is wrong. Noise-only nonempty returns are false alarms. Native receive validates the baseline CRC before returning bytes, but a returned chat cargo is not necessarily cargo-CRC validated. Exact byte comparison nevertheless checks the complete expected cargo. `summary.csv` reports match probability, or false-alarm probability for noise, with 95% Wilson intervals. It also reports the new minus reference rate and a 95% percentile bootstrap interval that resamples paired recordings, along with discordant pair counts. A zero-width bootstrap interval when all observed pairs agree does not prove that the difference is zero. Small trial counts give broad or unstable uncertainty and cannot establish rare false-alarm rates. These intervals are per cell and are not adjusted for multiple comparisons. Results characterize these parameter choices and the bounded search only.
