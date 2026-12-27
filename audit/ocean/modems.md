# Acoustic receiver and JANUS review

**Keep the Doppler predictor offline.** The first second passed at both
sites. Later Singapore windows exceeded the error budget even with
perfect access to the preceding phase. No measured modem packet error
curve qualified.

## U19 and U27 findings

Reviewed the local changes against ARDORA `a10da33c` with INET
`d32fbda9`. The [feedback comparison](../../doc/project/evidence/model/acoustic/reception-end.md)
uses the same rounded coded block lengths in the predicted and actual
transmissions. Its reception-end deadline remains exclusive.

Two U19 defects affected inputs beyond the original comparison.

* The transmitter could load `bpsk-136` metadata declaring a different
  modulation or coding. Separate metadata files at the two ends could
  agree on profile ID, airtime and length while describing different
  signals. The common profile reader now reserves that ID for uncoded
  BPSK at either end. The table fixture rejects a relabelled synthetic
  profile. The flat and faded controls still pass.
* For band probabilities 2 × 10⁻¹⁸ and zero, subtracting success from
  one returned zero in double precision. This skipped a required draw.
  The receiver now uses the algebraically equivalent rationalized
  expression near unity success. Imported replay run 13 verifies
  probability 10⁻¹⁸ within 10⁻³⁰ and exactly one draw. This probes
  decision semantics, far below the resolution of the random source.

The JANUS check against [ANEP-87 A v2](../../doc/project/evidence/protocol/janus/standards.md),
Table I and Annex D Tables XXV–XXVII on printed pages D-32–34,
supports the original class 8 type 50 mapping. Table XXV assigns
bit 26 to AIS. The pseudo-XML omits it. The station correctly
distinguishes unsupported AIS and WMO1 from malformed frames.
Additional checks reject empty selections and raw field overflows
and pin all four raw fields at their maxima. The station selects
reports only. Response and physical interoperability remain open.

All five fixtures passed in release and debug, 24 runs per mode
including the expected invalid-length error. The independent
complex-gain and bit-product comparison also passed.

```sh
source ./setenv
python3 tests/validation/acoustic/check_bands.py
for mode in release debug; do
    MODE=$mode tests/run-test tests/unit/AcousticPerTable_1.test \
        tests/module/ImportedAcousticPer_1.test tests/module/AcousticTwoBandInvalidLength.test \
        tests/protocol/janus/JanusEnvironmentalRequest.test tests/protocol/janus/JanusChatCargo.test || exit 1
done
```

## U34 predeclared field comparison

Use the [Underwater Acoustic Channel Repository v1.0](https://doi.org/10.5281/zenodo.21287414)
by Li et al. (CC BY 4.0). Use Black (Mariana Trench) for development
and reserve Red 1 (Singapore) for a separate site check. Freeze the
following decisions before examining the phase series. Keep receiver
one, the first second, nonoverlapping 10 ms rectangular integration
windows and no noise. Check the source file digest and all-receiver
tap energy against the [repository normalization](https://uwa-channels.github.io/docs/file_specifications/)
to relative tolerance 1e-5. Reject missing phase, unhandled resampling,
nonfinite values or truncated series. Use the phase clock of the
source, including the sample at the one-second boundary.

The receiver estimates a common frequency offset from the previous
window's phase endpoints. Predict coherent power retention in the next
window using a constant phase ramp with that offset, relative to a
unit carrier with no frequency correction. Compare the prediction
against the squared magnitude of the mean complex phasor from the
actual phase series in the next window. Separately evaluate residual
power retention after subtracting the predicted ramp. Require maximum
absolute prediction error at most 0.01 and minimum corrected retention
at least 0.99 across all 99 predictions per site. These are engineering
targets for a one percentage point power budget. No model fitting,
selection of good windows or confidence interval over correlated
windows. A failure at either site rules out this operating assumption
for both sites together. This screens a common-phase approximation
only. It cannot qualify individual paths, a waveform decoder or packet
error probabilities.

## What the recordings support

The [authors’ site inventory](https://uwa-channels.github.io/channels/)
identifies Black as a moored 18 kHz experiment and Red as a drifting
25 kHz experiment. The files contain channel estimates from separate
deployments. The stored common phase `phi_hat` is sampled at the delay
rate, 25,000 and 19,200 Hz respectively. The rate for the impulse
responses is much lower. Dividing a phase difference by 2π times
10 ms gives cycles per second on the transmitter clock. For example,
a quarter-cycle change predicts 25 Hz over the next window. The
predictor uses the geometric sum of a sampled sinusoid. The reference
sums the recorded complex phasors individually.

| First second | Total normalized tap energy | Predicted offset (Hz) | Minimum uncorrected | Largest absolute error | Minimum corrected | Failed |
|---|---:|---:|---:|---:|---:|---:|
| Black | 4 | −4.197 to 0.633 | 0.993985 | 0.000234 | 0.999990 | 0/99 |
| Red 1 | 1.5 | 0.208 to 3.541 | 0.995948 | 0.001910 | 0.999276 | 0/99 |

Even uncorrected power met 0.99 in both first seconds. To investigate,
repeat on every later complete second, restarting the predictor each
second. This secondary check was added after the initial comparison.

| Later seconds | Minimum uncorrected | Largest absolute error | Minimum corrected | Failed |
|---|---:|---:|---:|---:|
| Black, 35 s | 0.989174 | 0.000421 | 0.999993 | 0/3,465 |
| Red 1, 46 s | 0.979216 | 0.019756 | 0.974575 | 26/4,554 |

A second calculation summing both the predicted and observed phasors
directly confirmed the 26 failures. The largest prediction error and
lowest corrected power occurred in different windows starting at
42.69 and 43.27 s respectively. The correction can make retention
worse. Test a shorter update interval on fresh records before use.

The [offline checker](../../tests/validation/acoustic/check_doppler.py)
also compares 12,000 emitted cycles from a moving source against
independent arrival durations of 0.998, 1 and 1.002 s for closing
speeds of 3, 0 and −3 m/s at 1,500 m/s. Constant offsets check both
signs and an abrupt 100 Hz step checks loss and recovery. No change
to the simulator’s radial-speed penalty, packet duration or RNG follows.

Use Python 3.12 with NumPy 2.5.5 and h5py 3.16.0 for the measured run.
Omit `--data` for synthetic checks alone. The checker verifies SHA-256
against the two files whose MD5 matched Zenodo’s published digests.

```sh
data=$(mktemp -d)
for file in black.mat red_1.mat; do
    curl -fL "https://zenodo.org/records/21287414/files/$file?download=1" -o "$data/$file" || exit 1
done
python3 tests/validation/acoustic/check_doppler.py --data "$data"
```

These normalized taps give no absolute received power. Neither file
pairs transmitted JANUS or U19 frames with receiver eligibility,
whole-frame signal quality and decoded outcomes. The
[modem qualification criteria](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md)
still require independent deployments with all eligible attempts,
including misses. Keep those data separate from this phase comparison.
