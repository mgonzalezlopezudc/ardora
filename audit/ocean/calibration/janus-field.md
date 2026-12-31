# JANUS v4 field acquisition and held-out verification

The field packet error profile remains unqualified. The checks below can
evaluate a new collection of synchronized offers and receiver observations.
The screened collections cannot supply the evidence required for this
receiver and the synthetic run exercises the checks only.
[U59 qualification](../../../showcases/observatoryiv/CALIBRATION.md) ·
[Evidence gate](../../../plan/pending/maritime-next-five.md#p1-evidence-gate-and-calibration-protocol).

## Screen the existing sources

The [field availability follow-up](field-availability.md) checks the
Askö profile inventory and SODAC support bounds against this gate and
screens additional SuM sea and tank measurements.

| Collection | Check and disposition |
|---|---|
| Askö, Baltic Sea, 2023 | A byte-for-byte replay of the [recorded import](asko-results.json) finds 52,116 confirmed version-3 frames at 550.208 ms. None match v4 at 1.100 s. Detector values and RSSI cannot supply the whole-frame mean SNIR, and logs lack receiver listening evidence. Keep the separate measured delivery comparison. [Published raw logs](https://doi.org/10.17632/8sbvv443wk.1) · [Askö analysis](README.md). |
| SODAC, Austevoll | The descriptor lists one 1.1 s medium-frequency JANUS reference captured at two receivers per cycle. The transmit-reference and hydrophone bundles require an IEEE login. The field waveform profile and transmitted bytes remain to be verified from an authorized copy. Even granting independence to all 80 cycles, the predeclared split would yield 32 holdout groups and at most 64 receiver observations total. The best possible three-bin half-width is about 0.274, so access could support instrumentation and decoder development without resolving the sample-size limit. [Dataset file inventory and access](https://ieee-dataport.org/open-access/sfi-smart-ocean-dataset-underwater-acoustic-communications) · [Descriptor, Table V and figure 3](https://doi.org/10.1109/IEEEDATA.2025.3577998). |
| La Spezia, 2024 | The trial reports 16-byte JANUS packets at 10 kHz or in the 28 kHz E band. The public paper summarizes link delivery, and the underlying dataset is available by request. The packet and bands differ from the selected profile. [Sea campaign, Table 2 and data availability](https://www.mdpi.com/2079-9292/15/2/358). |
| Lehigh fast-mode tests, 2020–2021 | The public table includes baseline packet error measurements, but the acoustic bandwidths of 22–38 kHz differ from the 4.160 kHz binding. [Dissertation, Table 3.3](https://preserve.lehigh.edu/system/files/derivatives/coverpage/394844.pdf#page=57) · [Fast-mode study](https://par.nsf.gov/servlets/purl/10430268). |
| SubNet 2009 | The study reports packet errors and SNR for a historical JANUS format in a similar band. Its wake tones, chirp synchronization and silences differ from the selected v4 baseline. [Signal format, §II.A](https://signet.dei.unipd.it/underwater/media/download/338#page=1). |

## Prepare the collection

1. **Freeze the acquisition design.** Define the channel population in
   terms of site, season, deployment geometry, receiver, firmware and
   interference conditions. Pin the export and decoder versions, legal
   use and redistribution terms, and actual acoustic frame settings.
   Choose exactly one band-A baseline profile. The wire version is 4
   in a 64-bit frame, including an 8-bit CRC over the preceding 56
   bits. The application data block is 34 bits. The table binding calls
   all 64 bits its payload. The center frequency is 11,520 Hz and the
   bandwidth is 4,160 Hz, with frequency-hopped binary FSK and
   interleaved rate-1/2 convolutional coding. The 6.25 ms chips give a
   200 ms preamble (32 chips) and 900 ms data phase (144 chips),
   with zero separate PHY header duration. Send the 1.100 s baseline
   alone, with wake tones and cargo disabled. Pin nominal timing and
   the permitted timing measurement error before deployment. Use an
   independently captured reference to verify both phase lengths and
   the band, hopping, coding, frame version and CRC.
   [ANEP-87 A v2 catalog, §2.1, Tables I and III](../../../doc/project/evidence/standard/nato/anep-87-a-v2/catalog.md) ·
   [JANUS radio binding](../../../src/ardora/physicallayer/wireless/janusper/JanusPerRadio.ned) ·
   [Phased profile](../../../src/ardora/physicallayer/wireless/janusper/JanusPerProfile.h).

2. **Record each scheduled transmission and receiver window.** Give
   each physical deployment group a collection-wide canonical ID.
   Map file names, recorder IDs and source-group aliases onto it before
   splitting. Receivers sharing a broadcast, repeated packets during
   a correlated cast, and records from overlapping imports stay in the
   same group. Acquire independent groups across the chosen conditions
   and substantiate independence after conditioning on the design.
   Keep the UTC schedule, confirmed acoustic transmit start and
   duration, original 8 bytes, emitter and intended receiver IDs.
   Preserve scheduled offers that were never transmitted. At each
   receiver retain timestamped continuous samples and state transitions
   across the full arrival window and clock uncertainty, including
   false starts and periods with no detection. Calibrate TX/RX clock
   offset and drift against a shared time reference, and record
   acoustic arrival alignment uncertainty independently of the
   decoder. Retain the raw source hash, channel, first sample index,
   sample count, rate, format and gain calibration. Log direction and
   endpoint position, depth, time, coordinate reference, and channel
   context so that geometry and power assumptions are reviewable.

3. **Reconstruct eligibility before decoding.** Use the timestamped
   receive-mode and competing-arrival logs, band configuration and
   calibrated target-signal power to reproduce the runtime trial.
   The receiver must accept a compatible and possible reception from
   its beginning and be able to complete that attempt in receiver mode.
   Check overlap in **arrival** order and record the earlier attempted
   signal if it prevents a new attempt. The dimensional receiver checks
   that the minimum target-signal power over the frame, integrated in
   frequency, meets the configured sensitivity. Set that sensitivity
   explicitly and relate field power and simulator power to the same
   reference. The native JANUS PER fixture uses −90 dBm as a synthetic
   comparison setting, and the −87 dBm JANUS energy detection
   threshold is used for channel sensing. Establish field equivalents
   with bench controls that straddle the listening, overlap, timing
   and sensitivity boundaries. If clock or power uncertainty changes
   the eligibility decision, resolve it before entering the row.
   [Whole-frame radio gate](../../../src/ardora/physicallayer/wireless/acousticper/AcousticPerRadio.cc) ·
   [Receiver decision](../../../src/ardora/physicallayer/wireless/acousticper/AcousticPerReceiver.cc) ·
   [Native fixture](../../../tests/protocol/janus/JanusPerReception.test).

4. **Measure the predictor from the whole receive window.** Estimate
   the desired-signal and noise-plus-interference power spectral
   densities on a calibrated common scale, with a predeclared
   separation method suitable for the recorded channel. A synchronized
   source reference, continuous receive capture, independent
   sounding and interleaved noise-only controls can establish that
   separation for a restricted collection. Retain estimation
   settings and the underlying values for missed detections as well
   as decoded packets. Match the dimensional receiver's mean of the
   pointwise linear signal-to-noise-and-interference ratio over the
   reception time and band. Convert the resulting positive linear
   value to dB as `10 * log10(mean_snir_linear)`. A noise-only comparison with
   independently varied interferer power and relative start times
   should verify the estimator's response to partial overlap.
   Report departures caused by synchronization, multipath, windowing,
   clipping and instrument noise. A modem RSSI or detection score
   alone provides no comparable statistic.

5. **Lock the study and keep holdout outcomes with a custodian.**
   Predeclare one increasing sequence of dB bin boundaries, at least
   three bins, and an interpolation domain that runs from the first
   to the last bin midpoint. Use a separate pilot for feasibility
   and exclude it from the frozen fit and holdout. Divide canonical
   groups by SHA-256 of collection ID, a NUL byte and group ID.
   The first floor(0.60 × group count) enter calibration, and the
   remaining groups enter holdout. Require 20 independent groups in
   each split, 30 eligible attempts and 10 contributing groups in
   every bin of each split, and check holdout coverage inside the
   midpoint domain. At three bins and zero residual, the requirement
   is at least 240 equally weighted independent holdout groups per bin.
   If a group can contribute to all three bins, 598 equally
   informative acquisition groups could yield 240 holdout groups;
   otherwise a larger collection is necessary. For a planning
   residual of 0.02, the remaining half-width budget of 0.08 raises
   the optimistic target to 375 holdout groups per bin. Repeated
   packets improve the within-group sample but leave the independent
   group count unchanged. Calculate attainable precision from the
   actual group weights before inspecting outcomes.

6. **Decode and release in order.** Validate the decoder independently
   on known v4 signals and CRC vectors, including wrong-version,
   wrong-identity, corruption, no-detection and aligned-interference
   controls. Check the transmitted frame against the actual recorded
   waveform. Release calibration outcomes first, record the frozen
   predictor digest and then release holdout outcomes. Record the
   decoder revision and independent access and freeze receipts. A
   detected but undecodable frame, a bad CRC, a wrong frame and a
   missed detection all count as failures for a known eligible
   attempt. A lost receiver recording is missing evidence and blocks
   qualification. In a control with 100 eligible attempts, 80
   detections and 60 decodes, the attempt failure rate is 40/100.
   Conditioning on the detector would instead yield 20/80.

## Normalized files

Use UTF-8 JSON with a collection directory. Nanoseconds are integer
ticks on one corrected UTC time base. IDs and evidence locators are
nonempty strings. A locator identifies a line, frame or sample span
in the hashed evidence indexes. Keep source and receiver IDs consistent
across exports and reuse the canonical locator for the same physical
record. Each scheduled
transmission has its own TX locator, and an RX waveform locator for a
transmitted offer may appear only within a single acquisition group.
The included fixture generator writes
examples of every required input file; it uses entirely synthetic
evidence. The field custodian prepares the inputs from independent
site and instrumentation records.

| File | Required contents |
|---|---|
| `design.json` | `schema` (`ardora-janus-field-v1`), `collection`, `kind` (`field` or `synthetic`), `population`, `license`, `decoder_version`, the exact [`profile` object](check_janus_field.py), `sensitivity_dbm`, `max_clock_error_ns`, `max_tx_error_ns`, `bin_edges_db`, `group_aliases` (source IDs to canonical IDs) and `evidence`. Supply each evidence role with its relative `file` and lowercase `sha256`. Roles are `acquisition`, `rights`, `profile`, `decoder_vectors`, `clock`, `eligibility`, `snir` and `groups`. Evidence files may index larger raw assets by digest, format and locator. |
| `inventory.json` | Arrays `offers` and `attempts`. Each offer has `group` (source alias), `offer` (unique within canonical group), `source`, `receivers`, `scheduled_ns`, `tx_start_ns`, `tx_duration_ns`, `tx_frame_hex` (eight bytes as lowercase hex), `tx_evidence`, `profile_id` and `no_transmission_reason`. For a known unsent offer set the three TX measurement fields to null and give its reason. |
| `inventory.json`, attempt rows | Supply one row per scheduled receiver. Keys are canonical `group`, `receiver` and `offer`. Include `arrival_ns` (start of the whole acoustic receive window), `clock_error_ns`, Boolean `listened_full_frame`, `band_matches` and `earlier_attempt_active`, numeric `min_signal_dbm`, `mean_snir_linear`, `ineligible_reason` and `rx_evidence`. Use null reason for an eligible attempt. Known exclusions are `not_transmitted`, `receiver_unavailable`, `band_mismatch`, `earlier_attempt` and `below_sensitivity`, in that order. Unsent rows have null receive inputs. Excluded rows have null mean SNIR. Signal power may be null when an independent state or band exclusion already determines the decision. |
| `calibration.json`, `holdout.json` | Arrays of eligible outcomes, joined on the same canonical key, each with `detected`, `rx_frame_hex`, `crc_ok`, `reason` and `decode_evidence`. Reasons are `no_detection`, `no_frame`, `bad_crc`, `wrong_frame` and `decoded`. A detected result with no recovered 8-byte candidate uses `no_frame` and null bytes/CRC. If bytes exist, the checker recomputes CRC and compares the frame with the offered bytes. An eligible outcome is required even if its predeclared bin contributes only to the clipped-out holdout region. |

The checker verifies evidence-file bytes against the digest references
at freeze, plus the key joins, exact profile fields, measured TX
duration tolerance, header version and CRC, and receiver-state
consistency. On the same receiver, it rejects two eligible attempts if
the second must start inside the first after accounting for timing
uncertainty. Simultaneous or ambiguously ordered arrivals require review
of the receiver's actual attempt order. Stage files and their filesystem
aliases cannot serve as acquisition evidence. The acquisition review
establishes rights, source completeness,
waveform conformance, decoder fidelity, clock and physical estimator
validity, and the independence of the canonical groups. A checksum pins
an artifact's contents. A reviewer still needs to inspect what those
contents establish. The design and report record the declared acquisition
kind independently of numeric equivalence.

## Run and interpret the test

Run this from the repository root with Python 3.11 or newer. For a
field study, collect and record each printed digest externally before
making the next stage's data available. The example creates the full
synthetic fixture to make the three steps reproducible.

```sh
export PYTHONDONTWRITEBYTECODE=1
work=$(mktemp -d)
python3 audit/ocean/calibration/test_check_janus_field.py "$work/control"
frozen=$(python3 audit/ocean/calibration/check_janus_field.py freeze "$work/control")
predictor=$(python3 audit/ocean/calibration/check_janus_field.py fit "$work/control" --frozen-sha256 "${frozen%% *}")
results=$(python3 audit/ocean/calibration/check_janus_field.py evaluate "$work/control" \
    --frozen-sha256 "${frozen%% *}" --predictor-sha256 "${predictor%% *}")
printf '%s\n' "$results"
diff -u audit/ocean/calibration/janus-field-control.json "$work/control/results.json"
python3 -m unittest discover -s audit/ocean/calibration -v
```

The stages write `frozen.json`, `predictor.json` and `results.json` to
the collection directory. A stage refuses to overwrite a previous
artifact. The freeze records full and clipped bin counts and blocks
infeasible precision before outcome access. The fit takes raw
failure proportions in each calibration bin. The test interpolates
between these probabilities in dB and compares against a constant
rate fitted to all eligible calibration attempts. Every bin in the
clipped holdout design is evaluated. The simultaneous weighted
Hoeffding bounds use group weights proportional to eligible attempt
counts and family alpha 0.05. Each entire interval for observed
minus predicted failure must lie in [−0.10, +0.10]. The comparison
also requires at least five successes and five failures in the
clipped holdout. Exit status 1 reports a completed comparison that
missed equivalence and retains its results. Status 2 reports a
protocol or evidence error. An equivalence pass concerns average
conditional failure on the studied mix inside the frozen domain.
Future refits, other channel populations and temporal error dependence
need separate evidence.

The [recorded synthetic control](janus-field-control.json) starts
from 10,500 scheduled receiver opportunities in 2,100 synthetic
groups, with 6,300 eligible attempts. Holdout contains 2,520 eligible
attempts including 116 missed detections. Clipping removes 82 outer
observations from scoring, leaving 2,438. The three residual intervals
in ascending SNIR order are [−0.0469, +0.0626], [−0.0544, +0.0524],
and [−0.0802, +0.0293]. Brier score, the mean squared probability
error, is 0.1884 for the fitted predictor and 0.2500 for the
calibration-only constant predictor. A shifted holdout with missed
detections substituted in the top bin fails equivalence, and replacing
independent groups with extra correlated packets fails the feasible
precision check.

## Export a qualified predictor

After a passing evaluation, `export_janus_profile.py` rechecks the evidence
files, the frozen inventory, fitted predictor and holdout results against the
three externally recorded SHA-256 digests. It refuses to export a failed
holdout or overwrite an existing output directory. To export the synthetic
control, reuse the three stage outputs from the preceding example.

```sh
python3 audit/ocean/calibration/export_janus_profile.py "$work/control" "$work/export" \
    --frozen-sha256 "${frozen%% *}" --predictor-sha256 "${predictor%% *}" \
    --results-sha256 "${results%% *}"
```

The resulting `janus-per.profile` and `janus-per.csv` are selected explicitly
as the JanusPerRadio metadata and table files. Use the profile's `profileId`
and set the receiver's `analogModel.defaultSensitivity` to the recorded
`sensitivityDbm`. The receiver verifies the table digest and sensitivity and
stops if an attempted reception has SNIR outside the fitted midpoint domain.
The older synthetic table format clamps extrapolated values.
The profile retains the acquisition kind, population, license and stage digests.
An export of the control above is **synthetic**, even when it passes the gate.
The holdout qualification applies to average failure on the observed mix.
Transfer to other sites, channel distributions or correlated sequences requires
separate evidence.
