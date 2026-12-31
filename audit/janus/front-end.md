# JANUS sample front end

The optional sample-domain front end adds noise to the rendered waveform, applies fixed gain and frame-level automatic gain control (AGC), then clips and quantizes it. Defaults retain the previous white Gaussian noise stream and leave the waveform otherwise unchanged. The model describes a receiver impairment for simulation; it is not a calibrated modem or a JANUS interoperability requirement.

`noiseColor` is the lag-one coefficient of a stationary unit-variance AR(1) process, strictly between -1 and 1. Its per-sample standard deviation is supplied by the receiver, so changing the coefficient changes the spectrum while preserving total variance; it does not preserve power in any particular band. The filter restarts in its stationary distribution for each frame. Zero gives the original independent Gaussian samples. Impulses occur independently at each sample with probability `1 - exp(-impulseRate/sampleRate)`; their Gaussian amplitudes have conditional RMS `impulseRms`. Multiple events within one sample are represented by one impulse, so this approximation is most useful when the event rate is small relative to the sample rate. An empty noise vector disables both noise processes.

`gain` scales the mixture. A positive `agcTarget` then scales the whole nonzero frame to that RMS; this idealized frame-level control has no attack, release or saturation dynamics, and cancels a positive fixed gain. A positive `fullScale` clips symmetrically. If `adcBits` is nonzero, quantization follows clipping using `2^(adcBits-1)-1` positive steps and the same number of negative steps, including zero and both endpoints. ADC resolution must be 2–24 bits and requires a positive full scale. A zero frame remains zero under AGC. These controls are disabled at their zero defaults except `gain`, whose default is one.

The corresponding NED settings are `sampleNoiseColor`, `sampleImpulseRate`
(in Hz), `sampleImpulseRms`, `sampleGain`, `sampleAgcTarget`, `sampleFullScale`
and `sampleAdcBits`. Signal amplitudes are in square-root watts before gain.
The [continuous example](../../examples/janus/omnetpp.ini) uses a target RMS
of 0.15, full scale 1 and a 12-bit converter.

## Autonomous operation

With `sampleAutonomous`, the receiver keeps both Gaussian generators,
the previous colored noise sample and the gain estimate across blocks.
The causal automatic gain control tracks squared amplitude after fixed
gain. It uses a 10 ms exponential time constant for rising power and
100 ms for falling power. Each sample is scaled to the target using
the current estimate before clipping and quantization. This can clip
a sudden onset while the estimate catches up. The MAC uses the noisy
input before fixed gain, so changing the ADC range cannot change the
measured channel power. [JanusStream_1](../../tests/unit/JanusStream_1.test)
compares a single block with uneven partitions, including an odd number
of random draws, and checks tone power with gain set to zero.
