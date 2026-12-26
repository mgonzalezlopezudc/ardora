# Analytical acoustic reception

At one kilometre your signal sits 20 dB above the noise. Widen the
listening band. How much of that margin survives at the edges?

Reproduce the reference calculation first. Then change the noise spectrum
and check the margin across the wider band.

`AcousticRadioMedium` carries the packet between the radios. Read the received
power, then the noise integrated across the same band. A single value at the
centre frequency can hide a weak band edge.

Each ARDORA run sends a single abstract packet between stationary
generic radios. The dimensional acoustic medium keeps power as a
function of time and frequency. The reference powers are synthetic.
These runs exercise the link budget without a modem waveform or a
measured packet error curve.

- ReferenceBudget uses matched 1 kHz bands at 12 kHz over 1 km. Its spreading
  factor includes Thorp absorption to produce exactly 60 dB of total loss and
  a 20 dB signal-to-noise ratio under the documented reference convention.
- AmbientNoise replaces flat background noise with the analytical frequency
  spectrum for the configured shipping and wind inputs.
- FrequencySelective applies the medium's ten-interval frequency-resolved
  attenuation to a 4.16 kHz band centered at 45 kHz over 10 km.

Follow the [Linux build](../../README.md#build-and-run-on-linux).
In the same shell, select a configuration from this directory.

```sh
ardora -u Cmdenv -c ReferenceBudget
ardora -u Cmdenv -c AmbientNoise
ardora -u Cmdenv -c FrequencySelective
```

The reference-power convention, numerical checks and limits are described in
the [acoustic link budget evidence](../../doc/project/evidence/model/acoustic/link-budget.md).
