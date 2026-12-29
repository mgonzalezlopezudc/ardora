# Physical wake-tone detector

`JanusPhysicalWake.test` exercises the optional receive-only detector with a
reservation sender and an initially sleeping decoder. The detector observes
medium arrivals at its own radio: it requires three contiguous, four-chip
narrowband tones at the JANUS edge, center, and opposite edge frequencies, from
the same transmitter. It checks each tone's minimum received power against
`wakeToneMinPower` and requires positive power. A successful sequence is subject
to the configured `wakeProbability`; detection starts the existing decoder
startup and awake interval at the end of the third tone. Radio shutdown interrupts
the sequence. The controls suppress the tones, raise the power threshold above
the source power, force a missed draw, and extend startup past the preamble.

This is a packet-level detector abstraction, not a waveform correlator. Its
frequency, duration and received-power checks do not model interference,
frequency error, or false detection from ambient noise. `falseWakeTime` remains
the explicit synthetic false-event control. The underlying radio continues
listening while the decoder is asleep, and the optional decoder battery and
power states use the same accounting as the private marker experiment. The
`wakeDetectorMode` default remains `marker`; select `tones` to use the physical
precursor instead. The baseline and its reservation must still be decoded while
the decoder is ready and awake.
