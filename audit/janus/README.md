# JANUS version 4 qualification at ea273063

See the [subsequent sample receiver and channel qualification](qualification.md) for the blind receiver, independent reference exchange, measured replay and additional native checks.

**Use the chip receiver for studies of relative arrival time or narrowband interference.** In the Band A experiment below, the minimum signal-to-noise-and-interference ratio (SNIR) receiver lost every equal-power overlapping frame. The chip receiver delivered the first frame when the second started two chips later. The statistical receiver produced an intermediate result that depends on a synthetic table.

This study covers ARDORA commit `ea273063052e82fe47e0ac8b7600e9f06fa6a9eb`, INET `d32fbda99f` and OMNeT++ 6.5.0. It uses NATO ANEP-87 Edition A Version 2. It establishes packet and symbol behavior for selected cases. Waveform interoperability, field performance and calibrated probabilities remain open.

## What the regression suite establishes

Three read-only reviews examined disjoint sets of 9, 10 and 10 fixtures against the standard and test helpers, independently of implementation code. The coordinator checked the combined inventory, critical assertions and clause interpretations, then compared the findings with executable evidence. This was a single review per assignment with coordinator reconciliation. All **29 fixtures passed in each of debug and release**. The counts below exclude the new exchange probe and receiver study so that subsequent evidence cannot retroactively improve the pinned suite.

| Scoped requirements | Debug | Release |
|---|---:|---:|
| Covered | 9 | 9 |
| Partially covered | 11 | 11 |
| Outside the v4 profile | 1 | 1 |
| Uncovered or unresolved in this selection | 0 | 0 |
| Total | 21 | 21 |

[Requirements](requirements.csv) carries forward J01–J16, including separate J08a and J08b, and adds the band presets, chat, environmental request and adaptive tracking. The denominator is a selected set of obligations and recommendations. It excludes other Annex D applications and any general certification claim. J16 remains visible because Table I and Annex E define legacy interpretation. Rejecting v3 is a local profile decision.

[Fixture evidence](fixtures.csv) maps 71 assertion groups and 29 bounded findings to the 29 paths. Each slash separates groups. The group ID precedes relevance (N normative, R recommended, P profile-specific, L local regression, M research model), effectiveness (E effective, P partial, I indirect), applicable requirement IDs, source line ranges and the observed claim. A plus sign names complementary evidence. Unpaired groups are unique for their stated observation. Local and research groups add no standards obligations. Both modes enforce the listed comparisons through explicit exceptions, JanusCheck.h or harness diagnostics. High confidence refers to a visible limit of the comparison. Medium severity identifies a missed condition that could affect a bounded scenario, while low severity concerns narrow endpoint or helper checks with limited impact.

The most consequential limits are these.

* **Cargo and reservation.** A correct baseline can reserve time even if the following cargo fails. JanusCargoLoss checks the decision at 4.2 s and earliest departure at 8.98 s, but an excessively long hold can pass. Observe clear and busy decisions on either side of expiry and verify the identity of the eventual departure. A longer reservation is permitted under Table XXIX.
* **Access and repeats.** The estimator tests exercise the strict 3 dB boundary and different tracking speeds. The estimator formula is a model choice. Missing clear callbacks can satisfy negative busy checks in IdleAccess and ScheduledService. The scheduled sender also checks some follow-up bytes only when the payload already equals 42. Require an explicit decision at each boundary and compare every received payload.
* **Wake-up.** WakeTones observes all three transmitted tones, their order, duration and the recommended gap. PhysicalWake checks detection counts and announcement outcomes. A detector triggered by the first strong tone could pass. Interrupt or reorder the tones and observe decoder readiness before the preamble. The private 255/63 marker sequence cannot demonstrate contiguous Annex D cargo.
* **Applications.** The environmental request vectors cover the selected D.008.50 fields. The ARDORA-ENV1 reply is a research format. Requested modem operation and a WMO reply remain outside those checks.

## Independent bit and symbol exchange

[interop.py](interop.py) builds the convolutional encoder, interleaver, deinterleaver, Viterbi decoder, CRC and hopping functions from the [pinned public C toolkit](https://github.com/janus-uw/reference/tree/f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415/c/src/c/janus) in a temporary directory. [Codec.test](Codec.test) exchanges complete bin streams with it. The toolkit runs in a separate process from the simulator.

The toolkit declares version 3 in defaults.h. Its tx.c places payload bits at the beginning of a zero-filled block, and rx.c keeps the first payload-length bits. On the same v4 bytes, this suffix convention failed to recover the original frame in **both directions for all six vectors**. The following explicit adaptations let us compare the shared components.

1. Prepend eight zeros independently to baseline and cargo and discard the prefix on decoding (§2.1.3). The reference Viterbi decoder receives ideal 0/255 decisions.
2. Continue hopping across the baseline and cargo, then restart every 1,872 chips (§2.1.6 ¶6). With prefix handling already corrected, the unwrapped toolkit index first differs at zero-based chip 1,872 in the longest vector.
3. Supply the v4 frame layout externally. The selected toolkit has no 011-02 chat application. Reverse the input bits within each byte and the resulting 16-bit remainder around the reflected toolkit CRC routine to implement ARDORA's MSB-first, zero-initialized, high-byte-first convention.

| Baseline hex | Cargo including CRC | Compared bins |
|---|---:|---:|
| 4201020000000011 | 0 | 176 |
| 4607060800002a7b | 0 | 176 |
| 460b0808188ff874 | 4 | 256 |
| 460b0848f88ff821 | 32 | 704 |
| 460b0892008ff84d | 100 | 1,792 |
| 460b0913f88ff835 | 480 | 7,872 |

All six adapted exchanges matched every bin, the deinterleaved parity bits, CRCs and recovered bytes. The two-byte text is OK. Longer texts cycle through printable characters. Frequency checks translate the bins into lower edges for the five Table III presets using the toolkit offset formula. The five-band comparison is arithmetic. A separate Band A check renders each ARDORA bin stream as samples and recovers its bytes with the offline receiver. Neither check exercises the toolkit’s full modem or application parser.

The probe also rejects a damaged preamble, wrong hop pair and damaged cargo CRC, and distinguishes strict parity rejection from correction of a single encoded substitution. [mutation.py](mutation.py) exchanges neighboring interleaved bits 32–63 of each cargo block in both encoding and strict recovery in a temporary code copy. The old prefix and round-trip fixture **passed** with the fault. The independent exchange **failed** on the first chat frame. This reproduces finding F25 in release mode.

### Follow-up regression and software modem

The [native regression](../../tests/unit/JanusExternalCodec_1.test) uses
[checked-in vectors](../../tests/unit/JanusExternalVectors.h) with no
external runtime dependency. The paired permutation also fails this test.
Run interop.py to check regeneration. Set `JANUS_WRITE_VECTORS=1` only
when intentionally updating the vectors after a successful exchange.

The [separate Python v4 model](modem.py) implements the two polynomial
filters, a 156-row hopping matrix, polynomial CRC division and clean
decoding using the second parity stream. It synthesizes 64 complex
baseband samples per chip on the Band A frequency grid with rectangular
windows and uses the strongest FFT bin to detect the tone. All six
received bin sequences and decoded frames matched. The detector assumes
known chip timing and frequency alignment. ARDORA exchanges symbols with
this model. It does not transmit sampled audio.

Direct verification against a third-party v4 modem remains open. The
additional [Mission Systems](https://github.com/mission-systems-pty-ltd/janus-c/blob/65f6c54065a9f6a359be99749e6a90631c3d7d9d/src/c/janus/defaults.h)
and [NTNU](https://github.com/Majaafa/NTNU_COM_JANUSxSDM/blob/b92cf5162e1324bb65aede033e00f0f5840aed4a/lib/janus-c-3.0.5/src/c/janus/defaults.h)
source snapshots both declare version 3.

## Receiver comparison

[Study.cc](Study.cc) injects identical offers directly into radios every 3 s. Both transmitters are 150 m from the receiver, with 1 µW target power, 1,500 m/s propagation and Band A chips of 6.25 ms. Each condition contains 32 offers. The nominal background density is −66.19093330626742 dBm/MHz. Sensitivity is −90 dBm. The busy detector is set to −45 dBm to permit the highest background during initialization. No MAC, sensing, queue or retry decision changes the arrival schedule.

The threshold receiver compares minimum SNIR against 3 dB. The chip model erases a bin unless its own energy exceeds the interfering and background energy there by more than 3 dB. The packet error rate (PER) receiver uses the paired medium and the [synthetic mean-SNIR curve](../../showcases/acousticsensitivity/contrast.csv). PER is conditional on a reception attempt and applies only to 64-bit baselines. All modes ran seed 42. PER also ran seeds 43–45 on receiver RNG 1. Seeds repeat across conditions, so differences across rows are paired. Repeating seed 42 reproduced every non-CPU field.

[Raw results](results.csv) contain 468 runs and 14,976 target offers. Each row gives the source settings, observed attempt and delivery counts and process CPU time per offer. The probe verifies actual transmission times, durations and counts for both sources. Acquisition for the chip model means all 32 preamble bins reached the decoder without erasure. [The build script](build.sh) inserts a counter into an isolated copy of the receiver immediately before decoding. The other models have no comparable preamble decision, so their cells are blank. A radio attempt alone does not establish acquisition.

### Relative arrival and near-far effects

The table gives exact target frames per offer for identical baseline transmissions. Positive offsets mean the competitor arrives later. At −1 chip the radio was already receiving the competitor and made zero target attempts in all modes and at all three powers.

| Interferer | Delay in chips | Threshold | Chip | Synthetic PER |
|---|---:|---:|---:|---:|
| 0.1 µW | 0 | 32/32 | 32/32 | 127/128 |
| 1 µW | 0 | 0/32 | 0/32 | 0/128 |
| 1 µW | 1 | 0/32 | 0/32 | 21/128 |
| 1 µW | 1.5 | 0/32 | 32/32 | 52/128 |
| 1 µW | 2 | 0/32 | 32/32 | 84/128 |
| 10 µW | 1.5 | 0/32 | 0/32 | 32/128 |
| 10 µW | 2 | 0/32 | 32/32 | 64/128 |

Every attempted chip-model baseline with an intact preamble decoded successfully in this grid. Half-chip overlap can put only half of an equal-power competing chip into the target slot. That gives about 3.01 dB before background, close to the configured threshold. More interference can erase the chip. The sampled boundary depends on this preamble, timing, power and noise. The 84/128 estimate has a 95% Wilson interval of roughly 57–73% under independent Bernoulli draws. The repeated deterministic observations measure repeatability, not field uncertainty.

### Noise, pulses and cargo

* With background alone, threshold delivery changed from 32/32 at +24 dB to 0/32 at +25 dB relative to nominal. Chip delivery changed from 32/32 at +38 dB to 0/32 at +39 dB. The approximately 14 dB difference is consistent with concentrating wanted energy into one of 26 slots under flat noise. Synthetic PER delivered 72/128 at +19 dB and 3/128 at +22 dB.
* A tone index of 0, 1 or 2 selects a 160 Hz pulse centered at 9,440, 11,520 or 13,600 Hz. Pulses last 25 ms with 1 ns between successive transmissions. Index −1 denotes a competing baseline when pulses is one. At 10 µW, eight middle-frequency pulses from chip zero prevented chip acquisition in all 32 trials. Starting the same train at chip 40 allowed 32/32 deliveries. The threshold model lost both sets and the synthetic PER model delivered both sets completely. The pulses use wake-tone transmissions as interference, without a wake detector.
* Cargo 0 means baseline, 1 means valid OK chat and 2 means a deliberately altered CRC before encoding. Both tested receivers returned 32/32 clean chat frames. With the CRC fault both reported PHY success for all 32 but zero frames matched the intact bytes. This observable precedes MAC validation. Twenty 10 µW middle-frequency pulses starting at chip 176 left 32/32 intact chip-model chats and zero threshold deliveries. This narrowband case does not establish recovery from broadband cargo loss.

Successful arrivals took 1.2 s for baseline and 1.7 s for chat. Frame throughput counts exact logical bytes including headers and CRC over the 96 s observation window, giving 21.33 and 32 bit/s respectively at full delivery. Median simulation CPU per offer across baseline rows was 249 µs for threshold, 259 µs for PER and 445 µs for chip decoding. These process-clock measurements include simulation events, the probe and interference. They exclude compilation and are machine-dependent.

## Reproduction

Run from the ARDORA root with debug and release libraries built. Python 3.10 or later with assertions enabled, NumPy (tested with 2.3.5), a C compiler and the configured OMNeT++ toolchain are required. The checkout of the external source must be clean.

```bash
source setenv
work=$(mktemp -d)
git clone https://github.com/janus-uw/reference.git "$work/reference"
git -C "$work/reference" checkout --detach f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415
python3 audit/janus/interop.py "$work/reference"
python3 audit/janus/mutation.py "$work/reference"
mkdir "$work/study"
bash audit/janus/build.sh "$work/study"
python3 audit/janus/study.py "$work/study"
python3 audit/janus/check.py "$work/study/results.csv"
mapfile -t fixtures < <(git ls-files 'tests/*/*Janus*.test')
for mode in debug release; do
    MODE="$mode" tests/run-test --jobs 4 "${fixtures[@]}"
done
```

The [follow-up receiver and relay results](../../doc/project/evidence/model/janus/results.md) cover malformed wake sequences, reservation expiry and reliable delivery. The review counts above remain pinned to the original revision.

## Band A passband checks

With Python 3 and NumPy, run from the project root

```bash
python3 -B audit/janus/waveform.py check
python3 -B audit/janus/waveform.py export /tmp/janus.wav 460b0c08208848394f9f2c472e
python3 -B audit/janus/waveform.py verify /tmp/janus.wav 460b0c08208848394f9f2c472e
```

For an independent recording, replace the WAV path and expected logical
frame in the last command. Supply mono 48 kHz signed 16-bit PCM with the
preamble in the first five seconds. Use `--multiplier 2` or `--multiplier 4`
for extended chips. Export defaults to a 5% Tukey taper and accepts
`--square`. Acquisition uses the preamble, a constant frequency offset and
known chip duration. The decoder takes the frame length from the expected
hex string and compares the recovered bytes after decoding and CRC checks.

The six seeded trials combined two frames with three settings each.
With a start at sample 1739, noise and one substituted chip, all six
recovered the frame within three samples of the true onset and 1.15 Hz
of the injected shift. Silence failed acquisition. These synthetic trials
do not establish robustness to changing Doppler, clock drift or multipath.
External version 4 qualification still requires an independent recording
and its expected bytes or a modem endpoint.

## Time-varying Band A replay

Run `python3 -B audit/janus/channel_check.py` from the checkout. The
[receiver check](channel_check.py) reads the first three
[frozen vectors](../../tests/unit/JanusExternalVectors.h), two baselines
and one frame with cargo. It generates rectangular 300-sample chips at
48 kHz from the stored tone indices. The receiver gets only the expected
length. Both members of each pair use the same noise realization, with
seed 9174 for the sequence of three pairs.

The control has constant noise standard deviation 0.12. The second member
ramps the frequency offset from −12 to +12 Hz, adds a half-chip echo
at one quarter amplitude and raises the noise standard deviation to 0.42
after the preamble. All six decoded byte strings matched. Estimated onset
was sample 1739 in five cases and 1740 in the impaired cargo case, within
the existing ten-sample tolerance of sample 1739. Truncating that frame
at the end of the baseline produced the expected data-length failure.

Varying three factors together tests a combined condition. It cannot
attribute any error to a single factor, estimate a loss rate, or qualify
a field modem or the MAC's adaptive noise estimator.
