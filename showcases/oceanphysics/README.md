# Measured-channel phase and multipath replay

This experiment runs excerpts of two measured channel estimates through the
ARDORA dimensional multipath medium and the `AcousticPerRadio` receiver. The
opt-in phase tracker estimates a constant phase step from the preceding window
and removes it from the next window. Its output scales received signal power by
the squared magnitude of the corrected mean phasor. The receiver then uses a
**synthetic**, waveform-fitted uncoded BPSK packet-error table. These are not
measured modem outcomes and this experiment does not qualify a physical modem.
The waveform training, holdout and finite-band assumptions are described in
[audit/ocean/physical.md](../../audit/ocean/physical.md).

The measured inputs are Red 2 (Singapore) and Blue 1 (North Atlantic), receiver
1, from Li et al., *Underwater Acoustic Channel Repository*, version 1.0,
[DOI 10.5281/zenodo.21287414](https://doi.org/10.5281/zenodo.21287414),
licensed [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The files
`red_2.trace` and `blue_1.trace` are modified, short excerpts: the extractor
selects, normalizes, truncates and serializes the original estimates. The
repository's [file conventions](https://uwa-channels.github.io/docs/file_specifications/)
define `h_hat` and `phi_hat`. Input SHA-256 values are pinned in `extract.py`;
output SHA-256 values are pinned in `check.py`.

For each of 100 transmissions at 0.1 s intervals, the extractor takes the
channel snapshot at the corresponding source time. It keeps up to the 16
strongest delay bins near the strongest bin, truncates the retained spread to
less than 9 ms, divides each selected tap power by the total snapshot tap power,
and moves the earliest selected delay to zero. Retained power fractions range
from 0.566 to 0.835 for Red and 0.884 to 0.957 for Blue in these excerpts. The
absolute travel time is instead set by the scenario's 150 m range and 1500 m/s
sound speed. These are artificial geometry and link-budget choices, not the
recorded deployment geometry or an absolute channel-gain measurement. For phase,
the 10 ms preceding the modeled frame supplies the slope; the following window
supplies the actual phase used to calculate retention. Blue uses 98 samples,
10.0352 ms, for the nominal 10 ms frame. The first snapshot and phase windows
start at source-file time zero, while the simulator starts transmitting at 1 s.
A transmission between samples or outside the excerpt is an error; no repeat,
interpolation or extrapolation occurs.

The medium adds the selected delayed **powers**, not complex waveforms. It
therefore omits coherent interference between taps, equalization, resampling,
frequency-selective decoding, detection errors, receiver phase-estimation noise
and timing acquisition. All taps use the same geometric path loss. Applying a
single common-phase power factor to the whole frame is an abstraction, not a
runtime waveform synchronizer; it uses the stored phase of the current window
to calculate the simulated loss. The synthetic AWGN table was not trained on
multipath, so the resulting PERs are exploratory model outputs, not calibrated
field predictions. The table's carrier metadata is changed to match each measured
record, relying on the carrier-independent ideal baseband detector. The synthetic
control cases intentionally cross the fitted table's lower bound, where the model
clamps to the endpoint; their PERs should not be interpreted as extrapolation.

Run from the configured repository root with built release and debug libraries
and Python containing NumPy (the reported run used NumPy 2.5.5). Each command
fits the waveform once, generates both control traces and runs the seven
cases with up to two simulators at a time. Omit `--jobs` to use the
[shared worker limit](../../tests/maritime/performance.md#choose-a-worker-limit)
or use `--jobs 1` to run them in sequence.

```sh
source ./setenv
python3 showcases/oceanphysics/check.py --mode release --jobs 2 --output /tmp/oceanphysics-release
python3 showcases/oceanphysics/check.py --mode debug --jobs 2 --output /tmp/oceanphysics-debug
```

Each case writes its log, scalar file, vector file and calibration inputs
to a separate subdirectory. The checker writes `results.json` in the
original case order after all seven cases and the cross-case controls pass.

To check nine invalid inputs, reuse the generated Red calibration from
the corresponding build. The [boundary checker](../../tests/validation/check_replay_bounds.py)
requires the expected error for each input, including a tap spread exactly
equal to the frame duration and a transmission between replay samples.

```sh
python3 tests/validation/check_replay_bounds.py --mode release \
    --physics /tmp/oceanphysics-release --output /tmp/replay-bounds-release
```

To regenerate the excerpts, place the two original MAT files under `DATA` and
use Python with NumPy and h5py (the reported extraction used h5py 3.16.0); this checks the full-file digests before writing:

```sh
python3 showcases/oceanphysics/extract.py DATA OUTPUT
```

The checker verifies each arrival end time and compares every runtime mean SNIR to an independent integral of the
selected tap powers, propagation loss and phase retention. It checks every PER
lookup, the out-of-range count, decoded indications and the failure count
against the fitted table. A known constant phase ramp is a positive control for
tracking; a sudden ramp is a negative control because the preceding window
cannot predict it. A changed observed SNIR is also required to fail the oracle.
Those controls validate this abstraction; they do not prove receiver performance
at sea. See `results.json` for the individual observations.

In the release and debug runs reported here, both modes produced the same
counts. All 100 receptions in each row reached the PER decision, and all four
measured rows stayed within the table's fitted range:

| Scenario | Mean linear SNIR | Failed decisions | Outside table |
| --- | ---: | ---: | ---: |
| Red | 3.569230 | 46 / 100 | 0 |
| Red, compensated | 3.574948 | 46 / 100 | 0 |
| Blue | 5.496250 | 8 / 100 | 0 |
| Blue, compensated | 5.503617 | 8 / 100 | 0 |
| Synthetic constant ramp | 1.449060 | 98 / 100 | 66 |
| Constant ramp, compensated | 3.575332 | 46 / 100 | 0 |
| Synthetic sudden ramp, compensated | 1.449060 | 98 / 100 | 66 |

The modest SNIR changes and identical seeded decision counts in the measured
rows do not establish a useful improvement for these records. Samples from a
single deployment are correlated, and the difference between Red and Blue also
reflects the chosen scenario and channel excerpts. These counts are not field
modem measurements or independent deployment statistics.
