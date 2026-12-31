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

Each original candidate gets at most one new search of its first 66 chip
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
