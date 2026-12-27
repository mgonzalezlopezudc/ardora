# Acoustic physical evidence: short tracking and reference controls

**The 5 ms phase predictor passed two fresh channel files, but it is not yet a qualified modem receiver.** It estimates the next interval from the preceding interval's phase endpoints. The check uses the stored channel-estimation phase as if it were available without delay or noise. It does not decode a waveform, reproduce receiver-clock resampling, or establish packet error rate (PER). Keep this predictor offline.

## Tracking on measured channels

The earlier [10 ms experiment](modems.md) selected Black for development and Red 1 for the original site comparison. Later Red 1 windows exposed 26 failures against its predeclared limits: absolute predicted power-retention error at most 0.01 and corrected retention at least 0.99. We compared shorter intervals on that same Red 1 phase, then fixed 5 ms and those same limits before examining Red 2 and Blue 1. This is a new validation, not a predeclared test in the original experiment. It discards the incomplete final interval, uses receiver 1 and assesses every remaining complete adjacent pair, with no reset at second boundaries. Red 2 shares the Singapore deployment with Red 1, so it is a fresh record, not an independent site. Blue is a different North Atlantic deployment. Neither is a population sample of ocean channels.

The input is `phi_hat`, a recorded *estimate* that encodes common delay drift and phase, on the transmitter clock. In each interval the checker averages unit phasors and squares their magnitude to get coherent power retention. It predicts this value from a constant frequency offset estimated in the preceding interval. It also removes that ramp from the actual phase and calculates residual retention. A value of 1 means no coherent loss within that interval; it does not mean successful packet reception. The source provides [channel descriptions](https://uwa-channels.github.io/channels/) and the [phase and normalization conventions](https://uwa-channels.github.io/docs/file_specifications/). This computation omits multipath amplitudes, actual signal-to-noise ratio and receiver-clock time warping.

| Record | Interval | Minimum uncorrected | Largest prediction error | Minimum corrected | Failures / predictions |
|---|---:|---:|---:|---:|---:|
| Red 1, development | 5.000 ms | — | 0.00405437 | 0.996644 | 0 / 9,557 |
| Red 2, fresh | 5.000 ms | 0.99649659 | 0.00179237 | 0.999387 | 0 / 9,557 |
| Blue 1, fresh | 5.0176 ms | 0.99839464 | 0.000388814 | 0.99993193 | 0 / 10,419 |

Blue uses the nearest integer number of phase samples, 49 at 9765.625 Hz. Red uses 96 at 19200 Hz. Even the uncorrected minima of both fresh files exceed 0.99, so this check does not demonstrate a useful improvement for these records. Windows within each record are correlated: counts are not independent trials or confidence intervals. The checker verifies the exact files and all-receiver normalized tap energy, rejects nonfinite or truncated phase and unhandled resampling, and includes a sudden-offset negative control. The raw recordings are the [Underwater Acoustic Channel Repository v1.0](https://doi.org/10.5281/zenodo.21287414), Li et al., CC BY 4.0. Their published MD5 values matched before the SHA-256 values were pinned in the script.

```sh
python3 -m pip install numpy==2.5.5 h5py==3.16.0
mkdir -p /tmp/ardora-u34-data
for file in red_2.mat blue_1.mat; do
    curl -fL "https://zenodo.org/records/21287414/files/$file?download=1" -o "/tmp/ardora-u34-data/$file" || exit 1
done
python3 tests/validation/acoustic/check_fresh_tracking.py --data /tmp/ardora-u34-data
```

Without `--data`, only synthetic controls run. Measured verification needs both original files, about 398 MB total. The gate returns failure on either record, and therefore must not be used as evidence of broad suitability when it fails. Development Red 1 values above can be reproduced by changing the interval in a local analysis of the already pinned `red_1.mat`; the frozen checker deliberately evaluates only the fresh files.

## Reference performance and electrical accounting

The independent [reference checker](../../tests/validation/acoustic/check_physical_reference.py) compares a 136-bit ideal uncoded coherent BPSK packet in stationary additive white Gaussian noise with a seeded Gaussian detector. At 0, 4 and 8 dB bit-energy-to-noise-density ratio (Eb/N0), the analytical PERs are 0.99998549, 0.81928373 and 0.02563172; the detector returned 10,000, 8,131 and 242 failed packets out of 10,000 respectively. A six-standard-deviation binomial bound plus one count is a regression criterion, not a measured-modem uncertainty interval. The bit-error reference follows [MathWorks' theoretical AWGN model](https://www.mathworks.com/help/comm/ref/berawgn.html); independent bit errors give packet success `(1 - BER)^136`. A deliberately incorrect dB conversion is a negative control. Eb/N0 is not the whole-frame receiver SNIR, and a bandwidth and noise convention would be needed to convert between them. These ideal curves are a reference experiment only: they do not calibrate an actual modem, and are not installed as an ARDORA profile.

The same checker independently verifies the energy arithmetic behind the existing [synthetic runtime fixture](../../tests/module/AcousticModemEnergyProfile_1.test): 3.9 s at 8 W, 2 s at 0.5 W, and 4.1 s at 0.1 W consume 32.61 J, leaving 67.39 J from 100 J. This is a calculation checked against the previously reported runtime result, not a new simulator run. WHOI's [250029 assembly drawing](https://acomms.whoi.edu/wp-content/uploads/sites/20/2014/09/250029b-ASM-Micromodem-2-FSK-with-RFF-Power-Amplifier.pdf#page=1) specifies 0.82 W for idle and receive at 12 V. Ten seconds solely in those states consumes 8.2 J; a milliwatt/watt substitution is a negative control. The specification is not a recorded electrical trace and does not specify transmit power for a particular transducer, switching energy, or the duration of a wake-to-ready transition. It cannot validate whole-cycle modem energy.

```sh
python3 tests/validation/acoustic/check_physical_reference.py
```

The [modem evidence qualification](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md) still requires matched eligible attempts, whole-frame statistics and decoded outcomes, including missed detections, from independent deployments. For energy, record supply voltage and current alongside timestamped radio states for identified hardware, firmware and transducer. Until those observations exist, neither a field-calibrated PER profile nor whole-cycle energy validation is supported.

## Waveform-fitted synthetic modem profile and simulator replay

A separate experiment now fits an actual table from synthetic waveform decisions and runs that table through `AcousticPerRadio`. It is a synthetic modem experiment: no physical modem, measured decoding outcome, multipath, synchronization error, coding or hardware power trace is represented. It complements the analytical reference above; it does not meet the field qualification gate.

The [generator](../../showcases/acousticmodems/calibration/waveform_fit.py) sends independent random 136-bit frames through an ideal, uncoded coherent BPSK detector. Each bit is represented by eight rectangular waveform samples; independent Gaussian noise is added to each sample and an integrate-and-dump detector decides the bit. A frame fails if any bit is wrong. The training set uses 10,000 frames per knot at 2 through 8 dB Eb/N0 (seed 3491); separate 5,000-frame holdouts use seed 3492. At 5 dB, for example, training yields 5,581 errors and the holdout yields 2,793 errors, or PER 0.5581 and 0.5586. The maximum absolute knot discrepancy is 0.0116 at 4 dB. All seven levels pass a fixed six-standard-deviation comparison allowing for finite training and holdout counts.

The fit is the observed error fraction at each knot, with linear interpolation in dB. A further independent set of 5,000 frames at each of the six midpoints uses seed 3493. All pass a fixed comparison that adds 0.02 absolute tolerance for interpolation bias to the sampling bound; the largest absolute discrepancy is 0.0156 at 6.5 dB. Those tolerances test this synthetic experiment rather than promise that precision in the sea. The synthetic table converts Eb/N0 to whole-band SNIR using `SNIR = Eb/N0 × bitrate / noise bandwidth`, with a 13,600 bit/s bit rate and 13,600 Hz equivalent noise bandwidth. This convention is a modeling assumption needed to supply ARDORA's SNIR axis; the rectangular synthetic waveform has infinite spectral tails, so this finite-band equivalence is an abstraction, not a band-limited waveform simulation. Physical receiver bandwidths and statistics require a matching calibration. The fitted table and its metadata are generated under `/tmp`, and no existing profile is changed.

The [simulation](../../showcases/acousticmodems/waveform-energy.ini) generates 1,000 offers at 0.1 s intervals. The first 999 complete reception by the 100.95 s stop; the final offer is still propagating. Both release and debug runs reported 999 receiver attempts, 540 failed decisions and zero table-range violations. The observed mean SNIR was 5.130925 dB; interpolating the fitted table gives PER 0.52093035. The 540/999 failure fraction is within the checker's six-standard-deviation bound of 0.095834. The passive sink also receives packets carrying error indications, so its packet count is not a successful-decode count. The simulator makes probabilistic decisions from the table; it does not execute the sample-level detector during the replay.

The receiver has a synthetic state-based electrical consumer: 0.1 W idle and 0.5 W receiving. Its observed radio-state vector contains 90.92 s idle and 9.99 s receiving through the last transition at 100.91 s. The independent [run checker](../../showcases/acousticmodems/calibration/check_waveform_run.py) verifies the power at each state change, integrates the recorded intervals, and compares all 2,119 recorded storage samples. The maximum absolute discrepancy is 2.27 × 10⁻¹³ J in each build. The last recorded capacity is 985.913 J from 1,000 J; it is recorded at 100.91 s, not the later stop time. These numbers verify electrical accounting for the configured synthetic states, not modem energy in the field. The [negative-control checker](../../showcases/acousticmodems/calibration/check_waveform_negative.py) changes the fitted curve and a recorded receiving-power sample separately and requires both changes to be rejected.

The following commands require the project's prebuilt release and debug libraries and Python with NumPy 2.3.5. They do not build the simulator. Outputs remain under `/tmp`; the INI reads the generated profile from the supplied result directory.

```sh
python3 showcases/acousticmodems/calibration/waveform_fit.py /tmp/ardora-waveform-calibration > /tmp/ardora-waveform-fit.json
source ./setenv
for mode in release debug; do
    bin/ardora --"$mode" -u Cmdenv -f showcases/acousticmodems/waveform-energy.ini --result-dir=/tmp/ardora-waveform-calibration \
        --output-scalar-file="/tmp/ardora-waveform-$mode.sca" \
        --output-vector-file="/tmp/ardora-waveform-$mode.vec" || exit 1
    python3 showcases/acousticmodems/calibration/check_waveform_run.py \
        "/tmp/ardora-waveform-$mode.sca" "/tmp/ardora-waveform-$mode.vec" \
        /tmp/ardora-waveform-calibration/waveform-per.csv || exit 1
    python3 showcases/acousticmodems/calibration/check_waveform_negative.py \
        "/tmp/ardora-waveform-$mode.sca" "/tmp/ardora-waveform-$mode.vec" \
        /tmp/ardora-waveform-calibration/waveform-per.csv || exit 1
done
```
