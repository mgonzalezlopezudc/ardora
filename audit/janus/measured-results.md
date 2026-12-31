# JANUS measured-channel replay

An exploratory packet-error curve fitted on one measured channel record did
not reproduce the transition on a second record from the same deployment.
At an artificial in-band SNR of −6 dB, the fit predicts 0.475 packet error
probability. The held-out record produced 3 errors in 30 attempts (0.100).
The 30 attempts use just six channel windows, each with five independent noise
draws. Their common channels make them correlated, and this experiment does
not establish field packet error rate or qualify an ARDORA PER profile.

## Experiment

The [Underwater Acoustic Channel Library](https://uwa-channels.github.io/channels/blue/)
Blue channel was estimated from a mobile North Atlantic experiment in June
2010, at 13 kHz with 5 kHz bandwidth, a 3–7 km range and a 12-element
receiving array. Li et al.'s [repository v1.0](https://doi.org/10.5281/zenodo.21287414)
is CC BY 4.0. The normalized impulse responses are estimates from a probe,
not recordings of JANUS packets. `blue_1.mat` is the fitting record and
`blue_2.mat` the held-out record. They are separate records from the same
experiment, not independent deployments. Receiver element 1 is used.

The first frozen eight-byte ARDORA external vector is rendered as a 1.1 s
48 kHz Band A waveform. Its 11.44 kHz center is shifted to 13 kHz before
passing it through the authors' Python replay code, including its interpolated
time-varying taps and phase/delay-drift restoration. The result is shifted
back before decoding. This frequency translation assumes that the measured
baseband channel can represent Band A. It makes the main 4.16 kHz band fit
inside the measured 5 kHz band, but does not measure propagation at the
original JANUS frequencies. The estimated channels are normalized and do not
supply an absolute received level.

For each record, the replay starts at 0, 3, 6, 9, 12 and 15 seconds of the
channel. Each result gets five seeded independent white Gaussian noise draws
at each SNR in the table. The signal power is the replayed output energy divided
by the original frame duration. Noise variance is selected from its expected
power in a 4.16 kHz positive-frequency band, so the stated SNR is an artificial
signal-to-noise convention, not a measured whole-frame field SNIR. Noise is
added across the sampled passband, including the leading and trailing silence.
The offline receiver uses its default tracking and no equalizer. A missed
detection or any frame different from the transmitted eight bytes is an error.
All 30 offered waveforms at each level enter the denominator.

A logistic curve for error probability is fitted to the 210 fitting outcomes,
with a fixed 0.01 quadratic coefficient penalty. It is then evaluated without
refitting against 210 held-out outcomes. The fitted logit is
`−10.07662395 − 1.66259392 × SNR_dB`.
[Counts by record, channel window and SNR](measured-replay.csv) retain the
correlation structure and the prediction for each row.

| In-band SNR (dB) | Fit errors / attempts | Fitted PER | Holdout errors / attempts |
|---:|---:|---:|---:|
| −18 | 30 / 30 | 1.000 | 30 / 30 |
| −15 | 30 / 30 | 1.000 | 30 / 30 |
| −12 | 30 / 30 | 1.000 | 30 / 30 |
| −9 | 30 / 30 | 0.993 | 25 / 30 |
| −6 | 14 / 30 | 0.475 | 3 / 30 |
| −3 | 0 / 30 | 0.006 | 0 / 30 |
| 0 | 0 / 30 | <0.001 | 0 / 30 |

The largest absolute holdout discrepancy across these levels is approximately
0.375 at −6 dB. The small, selected set of windows and artificial noise do not
represent a population of deployments, and the same vector is repeated. The
comparison is a test of this software receiver and replay design, not an
estimate of operational reliability. Real ambient noise, front ends, modem
clock errors, transducers, detection eligibility and observed field outcomes
are absent. The requirements for a field-calibrated simulator curve remain in
the [JANUS acquisition protocol](../ocean/calibration/janus-field.md).

## Reproduction

Run from the checkout root with Python 3.14.4, NumPy 2.3.5, SciPy 1.16.3 and
h5py 3.16.0. The upstream replay package was checked out at commit
`6251c476db3a07da8309b6e2dfd3a5ec353bbbc3`. The downloaded files and package
remain in ignored `out/janus-replay/`. Use these commands for a fresh checkout.

```sh
mkdir -p out/janus-replay
python3 -m pip install --no-deps --target out/janus-replay/h5py h5py==3.16.0
git clone https://github.com/uwa-channels/python.git out/janus-replay/uwa-python
git -C out/janus-replay/uwa-python checkout 6251c476db3a07da8309b6e2dfd3a5ec353bbbc3
for file in blue_1.mat blue_2.mat; do
  curl -fL "https://zenodo.org/records/21287414/files/$file?download=1" -o "out/janus-replay/$file" || exit 1
done
OPENBLAS_NUM_THREADS=1 PYTHONPATH=out/janus-replay/h5py:out/janus-replay/uwa-python/src \
  python3 audit/janus/measured_replay.py --data out/janus-replay \
  --output out/janus-replay/reproduced.csv
cmp audit/janus/measured-replay.csv out/janus-replay/reproduced.csv
```

The script verifies Zenodo's published MD5 values, format, center frequency,
phase mode and aggregate tap normalization. SHA-256 values are
`11dc8eae246f44782fe1a4909af380d8f4da642f802fdcb17e083c63d0be07d1`
for Blue 1 and
`e9f3edf87207f65ec6f64b5c189b4e17c28ff215075b468fca7bb65ccfc9c72f`
for Blue 2. The receiver source SHA-256 was
`c761e150a112cdad9918a9b6c184545fdcd14492fbc0f82d04e5f93498fd6133`.
`waveform.py` was
`72ca45ac2a1794bdad785cfe4d570156595d5eca0ac8f19dfeabed89183362cc`.
The clean frequency-shifted waveform round trip and its decode pass, as does
the upstream `test_replay_basic` test. Reproduction checks exact CSV equality.
The random seed is 20261231. No ARDORA build or native simulation was run.
