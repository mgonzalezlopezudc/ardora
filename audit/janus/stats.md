# Paired native JANUS stream comparison

`stats.py` compares the legacy and advanced `JanusSampleStream` on exactly the
same recordings. Both use blind reception. The reference stream uses
one hypothesis and a fixed 0.12 threshold. The advanced stream enables
adaptive detection with a ceiling of 0.12, three hypotheses and staged
search. Each two-second recording arrives in 0.1-second blocks and contains
noise throughout. On positive trials a 1.1-second frame starts 0.5 seconds
into the recording. Neither receiver gets the arrival time.

To reproduce the paired trial set, run the following in a configured ARDORA
shell with the release libraries installed.

```sh
OPENBLAS_NUM_THREADS=1 MODE=release python3 audit/janus/stats.py --trials 8 --seed 20261231
```

The default three SNRs are −12, −6 and 0 dB. `--snr -12 -9 -6 0`,
`--trials N`, `--seed N`, `--channel-dir PATH` and `--work PATH` configure the
run. The default work directory `out/janus-stats` contains the binary
recordings, native decisions, `trials.csv`, and `summary.csv`. Existing files
in that directory are replaced. A run requires NumPy and SciPy and the full
`native-1.csv` and `native-2.csv` conversions described in
[sample-channel.md](sample-channel.md). The runner stops if either is absent. Runtime grows linearly with
trials and SNR count and depends strongly on receiver search cost.

The synthetic waveform is the independent Band A continuous-phase renderer
used by `matrix.py`. Each Blue waveform passes that same frame through one
converted time-varying FIR, starting at its first snapshot, with the complete
filter tail retained. The Python implementation convolves each tap snapshot
and interpolates the outputs at receiver sample time; it requires a contiguous
48 kHz delay grid. Additive real white Gaussian noise is independent between
trials and shared between modes within each trial. As in the
[five-band matrix](matrix.md), SNR compares mean signal power with
per-sample noise variance. For a filtered signal, sum the squared samples
including the tail and divide by the original 52,800 samples. Multiply
that power by 10^(−SNR/10) to obtain the noise variance. Noise-only
controls use the unit-amplitude synthetic reference to set noise power.

For each positive condition and mode, detection probability is the fraction
of offered recordings yielding at least one packet, regardless of its content.
For noise controls the same count is the probability of at least one false
packet per two-second recording. Packet
error rate (PER) is the fraction of offered recordings in which no delivered
packet equals the complete transmitted eight-byte frame. Duplicate or wrong
packets alongside a correct packet therefore do not increase PER. Inspect the
per-trial packet count for duplicates. These metrics have 95% Wilson binomial
intervals over recordings. `summary.csv` reports counts, denominators and probabilities. The trigger count includes
rejected and pending candidates. Projections count uncached spectral
calculations in the pilot search, excluding refinement and demodulation.

Bit error rate (BER) compares the first delivered packet with the expected
frame only when it has exactly eight bytes. Its denominator is the number of
bits in those comparable packets. Missing and differently sized packets are
excluded, so BER is conditional on delivery and cannot replace PER. The 95%
percentile interval resamples whole trials 2,000 times, preserving within-packet
bit dependence, and omits resamples without comparable bits. An empty BER or
interval means there were no comparable packets. At small sample counts this
bootstrap interval can be misleading or degenerate, especially with no bit
errors. It cannot bound the true BER in that case.

The intervals describe repeated noise draws conditional on the fixed waveform,
channel window, frame, and operating point. The modes are paired, but these
marginal intervals do not quantify uncertainty in their difference. Reusing a
single window per Blue record does not sample channel or deployment variability.
The Blue channels are normalized estimates around 13 kHz translated to Band A. They provide no measured JANUS outcomes or absolute path loss.
Interpolation and bandwidth
assumptions are described in [measured-results.md](measured-results.md) and
[sample-channel.md](sample-channel.md). These results do not establish field
performance or a production PER curve. Four default trials are a bounded smoke
comparison. Increase the trial count
for the precision needed by the decision.

## Observed comparison

The [192 receiver decisions](stats-trials.csv) cover 96 paired recordings.
The [summary](stats-summary.csv) gives counts and 95% intervals per
condition. Each cell below shows exact deliveries for the reference and
advanced receivers, in that order. Each mode received eight trials per
cell.

| Input | −12 dB | −6 dB | 0 dB |
| --- | ---: | ---: | ---: |
| Synthetic | 0 / 8 | 8 / 8 | 8 / 8 |
| Blue 1 | 0 / 8 | 8 / 8 | 8 / 8 |
| Blue 2 | 0 / 8 | 8 / 8 | 8 / 8 |
| Noise only, false deliveries | 0 / 0 | 0 / 0 | 0 / 0 |

At −12 dB the reference detector started no candidates. The advanced
detector started one per positive recording and recovered every frame.
On each channel, 8/8 gives a Wilson interval of 67.6–100% for detection.
For 0/8 the interval is 0–32.4%. Neither mode delivered incorrect bytes
or duplicates. Conditional BER was zero over 3,072 reference bits and
4,608 advanced bits. The two Blue records supply fixed channel responses
for synthetic signals, so this comparison cannot establish performance
on independent deployments.

On the 24 noise-only recordings, staged search used 2,146,560 spectral
projections compared with 3,486,144 for the reference, a 38.4% reduction.
Across all recordings the advanced receiver started 181 candidates
compared with 48 for the reference. Extra candidate processing can
offset search savings. These counts do not measure elapsed time.

The recorded run used eight batches of twelve inputs, seed 20261231
and the release library identified in the [adaptive matrix](matrix.md#adaptive-acquisition).
The SHA-256 digests of the converted inputs were
`1af23c6d5c9cbc3499a09ff70d64a38b2bd148c02228a070d7f02d335add412e`
for Blue 1 and
`9330fe1f64e6687a343790bbd4d438df9ea424842c1527f1f8069dc179f20548`
for Blue 2.
