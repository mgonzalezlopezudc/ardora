# Sample-domain successive cancellation

With `sampleCancellation` enabled, a validated baseline or complete
011-02 chat can reveal a weaker arrival. The receiver re-encodes the
decoded bytes into tones and uses its acquired onset and scale to locate
each chip. It fits sine and cosine components with a Tukey taper to
estimate phase and amplitude directly from the recording.

When two frames send the same tone in phase, the fitted amplitude includes
both. To preserve some of the weaker signal, subtraction is capped at the
lower quartile of the fitted data-chip amplitudes. This heuristic assumes
enough data tones are distinct and the stronger signal's gain is fairly
stable. Destructive interference, common codewords, rapid gain changes,
rectangular chips, multiple paths and varying Doppler can leave substantial
residuals or remove part of the weaker signal.

By default each candidate gets one new search of its first 66 chip
periods after subtraction. Candidates already waiting elsewhere in the
recording use the same residual. The retry waits for its own frame length
and suppresses an identical decoded frame. A cancellation count therefore
measures subtraction attempts. Count additional valid deliveries to measure
recovery.

[JanusCancellation_1](../../tests/unit/JanusCancellation_1.test) verifies
that an invalid header leaves the recording unchanged. It recovers the
weaker baseline at a peak amplitude ratio of 0.35 with offsets of zero and
20 chips. [JanusStream_1](../../tests/unit/JanusStream_1.test) exercises
the same mixture in blocks and includes a control with cancellation off.
Run 14 of [JanusSampleRadio](../../tests/protocol/janus/JanusSampleRadio.test)
sends two 011-02 messages with identical headers through separate radios
20 chips apart. The receiving application obtains `OK` followed by `NO`.

The cancellation API also offers an opt-in stationary channel fit through
`sampleCancellationDelay` (1–128 samples). Zero selects the original per-chip fit.
It reconstructs the decoded waveform and fits delayed sine and cosine copies
jointly across the entire frame. The resulting linear channel captures paths
within the configured delay window, including their phase and gain; a small
ridge penalty stabilizes the fit when adjacent passband taps are correlated.
The recording must contain the entire frame and the requested delayed tail,
and an invalid delay or incomplete tail leaves it unchanged. The fit assumes
one channel throughout the frame and the same taper as the generator. It can
also fit energy from an overlapping transmission, particularly shared tones,
so cancellation does not guarantee preservation or recovery of the weaker
frame. Paths outside the delay window, time-varying propagation and mismatched
waveforms remain unmodelled.

The cancellation fixture additionally constructs a direct path and a second
path 17 samples later, with gain 0.55, over a weaker frame of amplitude 0.35.
For both coincident and 20-chip-offset arrivals it compares the residual with
the independently generated weaker waveform. The fixture also checks the
delay bounds and incomplete-tail rejection.

Set `sampleCancellationPasses` to increase the maximum depth of a retry
chain. Two passes allow subtraction of two successive valid frames before
a third decode. The bound applies per chain, so other independent locks may
also subtract frames. The stream remembers decoded identities while their
onsets remain in the search buffer. Repeated bytes within two chips of an
earlier delivery are suppressed. Identical simultaneous packets therefore
cannot be counted as separate deliveries.

## Carrier alignment for the channel fit

A preamble can give enough timing accuracy for a successful decode while
leaving several cycles of carrier drift over a complete frame. When
Doppler compensation is enabled, the channel fit first compares the
phase of repeated occurrences of each known baseline tone. It searches
near the acquired scale for the strongest coherent sum within each bin,
then adds the energies across bins. This allows different channel phases
at different frequencies. The correction affects only subtraction.
It leaves the reported acquisition estimate unchanged.

The three-frame stream fixture uses two baselines and an 011-02 message
at relative amplitudes 1, 0.35 and 0.13, starting 0, 8 and 19 chips
apart from the first onset. It checks all three identities in order and
requires two subtractions with a maximum fitted delay of 24 samples.
