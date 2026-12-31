# JANUS pilot search and multiple reflections

The expanded receiver recovered **270 of 360** synthetic signal recordings, two more than the dynamic receiver. Both returned the same bytes on all 72 measured-channel replays. The small synthetic gain and identical replay results support keeping the extra processing optional.

Both configurations use coherent detection, motion search, dynamic tracking, whole-block integration and sparse echo removal. The expanded configuration enables a coherent preamble search after an unsuccessful decode and raises the echo limit from one to three. Each comparison uses identical samples, without supplying the correct onset, frame length, echo parameters or motion. Changing two options together limits attribution of the gains.

## Synthetic recordings

| Direct-path SNR per sample | Dynamic exact | Expanded exact | Expanded misses | Expanded wrong |
|---|---:|---:|---:|---:|
| −21 dB | 15 | 16 | 64 | 10 |
| −18 dB | 73 | 74 | 15 | 1 |
| −12 dB | 90 | 90 | 0 | 0 |
| −6 dB | 90 | 90 | 0 | 0 |

The two additional exact baselines came from a direct recording at −21 dB and a moving two-echo recording at −18 dB. Neither configuration recovered any of the 30 moving two-echo recordings at −21 dB. Both rejected all 120 noise controls. Among the 11 wrong raw outputs, two had an incorrect baseline and nine had correct headers with incorrect cargo. The comparison counts the bytes returned before application checks.

The [trial records](enhanced-trials.csv) and [cell summaries](enhanced-summary.csv) use the five grids, two frame types and waveform conventions of the [dynamic experiment](dynamic.md). The four conditions were direct, two echoes, smooth motion with two echoes and noise only. The echoes are delayed by 105 and 285 samples with signed pressure ratios +0.48 and −0.32. Each cell has three independent draws. The narrow sample and small difference do not establish an improvement across channels.

## Measured channels

Both receivers produced the following exact counts out of 12 attempts per cell. All other attempts were misses.

| In-band SNR | Blue 1 | Blue 2 |
|---|---:|---:|
| −12 dB | 0 | 1 |
| −6 dB | 9 | 11 |
| 0 dB | 12 | 12 |

These [native trials](measured-native-trials.csv) and [summaries](measured-native-summary.csv) use the [Blue replay data and frequency translation](measured-results.md). A synthesized Band A baseline passed through each of six measured windows per record with two independent noise draws per level. The receiver scanned the padded recording blindly. The current experiment fits no parameters. The fit and holdout labels identify the records used in the earlier offline study.

Here SNR refers to noise within 4,160 Hz, whereas the synthetic comparison uses full sample noise power. The six windows share the same deployment and repeats share channel estimates. Neither channel record contains an independently transmitted JANUS packet.

## Reproduction

The trials used the release sample decoder in the working tree based on `71a67e5d` with library SHA-256 `aacb09ab428cddb90e5a20ee84e7b4301398fc20c8adb11e6956f86d1dfcd222`. The subsequent radio change to infer v3 length in blind mode does not enter these standalone v4 calls. Build in release mode and prepare the [measured replay dependencies](measured-results.md). Use fresh directories under `out/`.

```sh
run="$PWD/.agents/skills/ardora-simulation/scripts/with-ardora"
"$run" env OPENBLAS_NUM_THREADS=1 MODE=release python3 audit/janus/dynamic.py \
  --enhanced --trials 3 --jobs 4 --batch-size 120 --seed 20270105 --work out/janus-enhanced-repeat
"$run" bash -c '
  export PYTHONPATH="$PWD/out/janus-replay/h5py:$PWD/out/janus-replay/uwa-python/src:$PYTHONPATH"
  OPENBLAS_NUM_THREADS=1 MODE=release python3 audit/janus/measured_native.py \
    --work out/janus-measured-repeat --jobs 2 --batch-size 36'
```
