# JANUS sample receiver and channel qualification

**Use the offline receiver to study acquisition, Doppler and echoes in Band A. Keep the fitted error curve out of operational predictions.** On the held-out channel record the curve predicted 47.5% packet errors at −6 dB, while the receiver lost 3 of 30 frames. The [direct v3 exchange](native-v3-reference-results.md) succeeded on two clean baselines using the reference framing. The [v3 cargo exchange](native-v3-cargo-reference-results.md) also passed for four and eight raw bytes in both directions. The [five-band dynamic trials](dynamic.md) recovered 457 of 640 signal frames with the new options, including only 22 of 160 at −21 dB. Independent version 4 modem interoperability remains open.

The [v4 chat recovery comparison](chat-recovery.md) increased exact outputs from 270 to 282 of 360 synthetic chat frames and reduced wrong outputs from seven to three.

The [multiple-echo and pilot search comparison](enhanced.md) added two exact recoveries in 360 synthetic signal recordings. On two measured channel records, both native configurations recovered the same 45 of 72 baseline replays.

This report covers the ARDORA working tree based on `cfd9c627` for the continuous receiver and `befe545b` for the earlier experiments and the installed debug and release libraries. The [monitor](tracking.py) processes one dominant frame per 48 kHz mono recording. It is an offline Python instrument. The optional native receiver now performs the same processing within an OMNeT++ reception decision. None of the following measurements qualifies hardware or changes the default simulated receiver.

The [recovery trials](recovery.md) compare motion and echo retries against the earlier coherent receiver. The [paired native campaign](campaign.md) extends the comparison to coherent reception and channel tracking across five bands. The [static channel model](rays.md#static-broadband-paths) also accepts imported paths and frequency-dependent losses. See the [direct waveform tests](native-reference-results.md) for the distinction between native decoding and transcoded exchange.

## What crossed the modem boundary

The [native codec test](interop.py) exchanges six codewords with components from the pinned C reference toolkit. It explicitly adapts the convolutional framing, hop wrap and CRC conventions. The monitor recovered all six rendered native outputs without a supplied onset or length. Separate PCM16 recordings from [frozen vectors](../../tests/unit/JanusExternalVectors.h) also matched byte for byte, from 8 through 488 bytes. One starts after five seconds of silence. Ten negative controls cover silence, noise, incomplete frames, invalid baseline and cargo CRCs, empty text, embedded padding and non-ASCII text. All were rejected. A CRC alone accepts a zero-filled chat payload, which is why the receiver checks the decoded text too.

The [unmodified reference modem 3.0.5](reference-results.md) emitted a version 3 baseline. The monitor decoded it with the zero-suffix option, and the reference receiver decoded a separately generated adapter waveform. The same receiver detected the version 4 control but reported no packet. This result leaves the cause unresolved. A future native exchange needs an independent peer supporting the same version and framing.

## Paired receiver trials

The monitor searches overlapping spectra for the 32-chip preamble over the recording and refines the strongest candidate using phase and timing. It uses the baseline CRC and version to screen candidates. For version 4 application 011-02 it derives the length and checks the reservation, plaintext eight-bit coding, sender, padding and cargo CRC. Other applications return only their baseline. The search covers nominal scale ±2% on a coarse grid. This search range does not guarantee successful tracking.

The fixed receiver keeps its initial frequency and clock estimate. The tracked receiver uses energy in the two candidate tones to select each chip, then updates its sampling rate from the phase change between chip halves. Early and late measurements correct timing every twelve chips or at a block boundary. The equalized receiver first estimates a regularized inverse filter from the known preamble and then tracks the filtered samples. This filter assumes the channel remains sufficiently stable over the frame.

Each entry counts exact recoveries from **12 identical inputs across receiver modes**. The [216 observations](synthetic.csv) use the same 12-byte chat frame, with randomized onsets and independent Gaussian noise across seeds 100–111. No incorrect frame was returned in this set. These are selected stress cases, with parameters chosen after pilot trials.

| Input | Fixed | Tracked | Tracked with equalization |
|---|---:|---:|---:|
| Stationary | 12 | 12 | 12 |
| Sinusoidal scale ±0.5% | 1 | 12 | 12 |
| Sinusoidal scale ±0.8% | 0 | 12 | 12 |
| Sinusoidal scale ±1.0% | 0 | 0 | 3 |
| Five echoes spaced 2.5 ms apart | 1 | 0 | 8 |
| Five echoes spaced 3.125 ms apart | 0 | 0 | 5 |

The time warp integrates one sinusoidal scale cycle over the frame, so tone frequency and chip duration change together. At ±0.8% the tracked receiver ended within 13.4 samples of the true endpoint. In the echo cases it could lock onto a later path. Even a successful equalized decode began up to 303 samples after the direct arrival, making that estimate unsuitable for first-arrival ranging. The [trial generator](qualification.py) records the gains and noise levels. It evaluates Doppler and multipath separately.

## Native simulation

The [SampleReceiver example](../../examples/janus/README.md#receive-passband-samples)
selects the [C++ sample receiver](../../src/ardora/physicallayer/wireless/janus/JanusSamples.cc).
The original comparison uses unstretched Band A at 300 samples per chip. In duration-based mode INET supplies
the arrival interval and transmitted chip count, which define the acquisition
window and the sizes of the two codewords. The receiver searches for the
preamble within the first four chips, demodulates the two candidate tones at
each hop, and deinterleaves their signed energy differences before Viterbi
decoding. A valid baseline can retain its reservation if the cargo fails.
On overlapping JANUS transmissions a final comparison with the candidate's
symbols prevents attributing a neighbor's decoded data to the wrong packet.

The [native comparison](native_samples.py) sent all 72 independently generated
Python observations through the installed release library in three modes.
It removed excess leading silence while preserving alignment to the search
grid. All 216 exact-recovery outcomes matched the table above. For every
successful frame the onset estimates agreed within 0.02 samples. The test
compares recovery against the expected bytes. Failed cases may yield a
baseline alone, a wrong cargo awaiting MAC validation, or no frame.
This is agreement between software implementations on selected inputs.

The [radio fixture](../../tests/protocol/janus/JanusSampleRadio.test) checks
the application bytes, text and arrival time. Runs 1–2 hold the channel fixed
at ±0.8% variation and switch tracking on. Runs 5–6 add five echoes and
switch equalization on. In both pairs only the second run delivers.
Run 3 introduces a generic interferer during cargo. Runs 7–8 introduce
another JANUS frame with the same header and different text 1 ms after the
first. Only the weak interferer permits the original delivery. Runs 0, 4
and 9 cover direct reception, equalization without echoes and rectangular
chips. Runs 10–12 repeat direct delivery and the two competing-sender
cases with continuous buffering. The [unit fixture](../../tests/unit/JanusSamples_1.test) additionally
checks six frozen vectors, CRC failure, timing, silence and invalid text.

With the release library installed, run the following in a configured
ARDORA shell. The comparison writes its records under `out/janus-native/`.

```sh
OPENBLAS_NUM_THREADS=1 python3 audit/janus/native_samples.py
MODE=release tests/run-test tests/unit/JanusSamples_1.test tests/protocol/janus/JanusSampleRadio.test
```

## Continuous receiver and varying channels

The [timing fixture](../../tests/protocol/janus/JanusContinuousSamples.test)
checks all five presets at multipliers 1 and 2, Band A at 4 and a moving
Band A source. All twelve delivered the expected bytes and met the arrival
deadline exactly with an 80 ppm receiver clock offset. In the motion case
the source travels 33 m before transmission. The remaining 117 m take
78 ms at 1,500 m/s. The approaching source compresses the burst to 1.089 s,
so the final arrival including 5 ms of tail is at 3.372 s. These tests
exercise selected dyadic durations. Resource use grows with chip count
and multiplier, and acquisition can lose lock under large clock errors.

A selected varying-channel control starts with a clean pilot and ramps
five echoes spaced 150 samples apart to unit amplitude. On that input
the fixed preamble equalizer missed the original text. Updating the
inverse filter from completed decisions recovered it. This control was
selected after a parameter sweep. It establishes a regression case for
adaptation, without estimating how often it improves a real channel.

Both [imported Blue records](sample-channel.md) delivered one baseline
each in native simulation. Each conversion used 131 snapshots over 1.3 s.
These two smoke tests exercise the converter, arrival timing and receiver.
They cannot estimate an error rate. The [external qualification procedure](external-qualification.md)
records the independent inputs still needed.

Before autonomous sampling was added, both build modes passed the five sample fixtures. The release suite
passed all 55 JANUS unit, module and protocol fixtures. Eight targeted
debug fixtures and six project receiver validation cases also passed.
The [example](../../examples/janus/README.md#schedule-delayed-samples)
describes the boundary between the continuous waveform buffer and
event-triggered detection.

## Autonomous receiver

The [radio clock](../../examples/janus/README.md#detect-frames-on-the-radio-clock)
runs without an INET reception attempt. The [native control](../../tests/protocol/janus/JanusAutonomous.test)
sets packet sensitivity to 30 dBm and receives a baseline from a 1 µW source.
It checks three [arrival paths](rays.md), an intentional miss with zero
receiver gain and an idle interval. The [stream fixture](../../tests/unit/JanusStream_1.test)
checks [front-end state](front-end.md), a preamble followed by a bad CRC
and [overlap recovery](cancellation.md). The last two
[carrier-sense runs](../../tests/protocol/janus/JanusCarrierSenseInterior.test)
check adaptive access with in-band and out-of-band interference.

In the 30 s release example, the buoy completed 154 searches, started 12
candidates, rejected six and delivered six baselines. It attempted six
subtractions. The sensor started no candidates in 106 searches. The
[synthetic matrix](matrix.md) compares bounded acquisition with autonomous
scanning on the same recordings. These tests describe simulation behavior.
They do not certify a modem or demonstrate field sensitivity.

## Adaptive acquisition and cancellation

The [adaptive example](../../examples/janus/README.md#compare-acquisition-at-low-signal-power)
runs a staged timing and Doppler search while acoustic paths evolve.
The buoy delivered six baselines from 41 candidates and rejected 35.
The [five-band comparison](matrix.md#adaptive-acquisition) recovered
161 of 200 frames, including 20 of 20 at −12 dB. The [paired statistical
comparison](stats.md) reports acquisition, packet errors, conditional
bit errors and false alarms with synthetic and measured channel inputs.
The [cancellation fixture](cancellation.md#carrier-alignment-for-the-channel-fit)
checks three overlapping signals independently of the noise study.

The [coherent stream](matrix.md#coherent-acquisition-and-pilot-validation)
recovered 183 of the same 200 frames. The [fresh-seed campaign](campaign.md#fresh-seed-comparison)
found improved recovery at −18 dB on stationary links alongside more
incorrect low-level decoder outputs. Verify baseline and cargo integrity
before counting an application delivery.

## Measured channels and standards evidence

The [measured replay](measured-results.md) uses 210 fitting and 210 held-out transmissions on separate records from one deployment. Each record supplies six channel windows reused across noise levels and draws. Synthetic noise and frequency translation limit the inference. The discrepancy at −6 dB warrants validation on independent deployments with recorded JANUS outcomes before adopting any fitted curve.

The [mandatory review](../../doc/project/evidence/model/janus/mandatory-audit.md) traces all 23 explicit obligations in the two project catalogs. Four additional native fixtures passed 17 runs per build mode. They check callback order, eight interior frequencies, seven contention thresholds and 1,431 plaintext chat lengths. They leave gaps between sampled frequencies, internal decision timing, random-number distribution and other cargo encodings. The offline trials are separate from that standards count.

## Reproduction

Run from the checkout root with Python 3.14.4, NumPy 2.3.5 and SciPy 1.16.3. The first block needs only these packages and the frozen header. Compare numerical outputs in the recorded environment because interpolation and rounding may vary across platforms.

```sh
export OPENBLAS_NUM_THREADS=1
mkdir -p out/janus-qual/tmp
python3 audit/janus/waveform.py check
python3 audit/janus/channel_check.py
python3 audit/janus/qualification.py >out/janus-qual/synthetic.csv
cmp audit/janus/synthetic.csv out/janus-qual/synthetic.csv
python3 audit/janus/qualification.py --decode out/janus-qual/vector-2.wav
```

Follow the [reference build](reference-results.md) and [measured replay](measured-results.md) instructions for the pinned external inputs. With both ARDORA build modes installed, run the native checks from a configured ARDORA shell.

```sh
TMPDIR="$PWD/out/janus-qual/tmp" python3 audit/janus/interop.py out/janus-reference/reference
for mode in debug release; do
  MODE="$mode" tests/run-test tests/protocol/janus/JanusInitialEstimateOrder.test \
    tests/protocol/janus/JanusCarrierSenseInterior.test \
    tests/protocol/janus/JanusContentionRetryThreshold.test \
    tests/unit/JanusCargoPaddingSweep_1.test || exit 1
done
make check-standards
```
