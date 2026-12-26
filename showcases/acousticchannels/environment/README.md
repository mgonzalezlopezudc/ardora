# Synthetic environment preparation

The hydrophone stays put. Halfway through a packet the noise level changes.
Where was the noise source at that instant?

Check a sample at a known position and time. Then turn the samples into a
replay so that the radio sees the change during reception.

From this directory run `python3 prepare.py example.json
/tmp/environment-replay`. Choose an output directory that does not exist yet.
The mobile dataset validator checks the resulting version 2 acoustic data in
`manifest.json`, the tracks and `links.csv`.

For light, copy the intervals from `optical-availability.txt` into
`MarineObservationSource.opticalAvailability`. An empty file means there is no
opportunity to send by light. Leave the dual-bearer mode off in that case
because it requires at least one interval.

`noise.csv` lists the sum of independent noise powers at the receiver in
watts. Use it to check a separate noise model. The acoustic replay does not
read it.

The example uses synthetic inputs. Coordinates are local to the scene and
measured in metres. The surface is at zero, positive z points up and the
flat bottom lies at the negative of the specified depth.

Between samples, the mobility model interpolates positions along a straight
line. The channel and the optical link keep their last sampled values. For
example, an obstruction that appears and disappears between samples can go
undetected. The final sample ends the validity interval. Keep the packet
duration and snapshot age within the limits in the manifest.

Heading and pitch in degrees set the transmitter axis and the outward
direction of the receiver. Both include the configured jitter offsets.
The extinction coefficient describes loss per metre due to turbidity and
other effects. A separate flag says whether an obstacle blocks the beam.

The optical model uses far-field geometry and a receiver sensitivity
threshold to predict when the link is available. Packet delivery also
depends on interference and reception. Check that the source, radios and
physical layer use the same positions, orientations and link parameters.

The approximation follows three straight paths. One joins the transmitter and
receiver directly. The others use mirror images to represent reflections at
the surface and bottom. Along each path the model accounts for sound speed and
the component of the current in the direction of travel.

The model applies inverse-square spreading, exponential absorption and the
specified power reflection coefficients. It adds the three powers without
tracking phase. The output gives the first arrival delay and the root mean
square (RMS) delay spread, a measure of how far apart the arrivals are in
time.

Supply sound speed explicitly. Temperature and salinity are recorded
separately. Attenuation is the same at every frequency. This model omits
refraction, phase, bottom slope and waveforms. For refracted paths use
the BELLHOP preparation workflow and match the inputs before comparing
arrivals.

Supply independent noise powers for the receiver bandwidth. The preparation
step adds them directly, so apply any propagation and bandwidth corrections
beforehand.

An individual sample can supply an `ocean` object containing `layers`,
`reflectionPower` and `absorptionPerM`. It replaces these values for that
sample until the next sample. The bottom depth remains global. This permits
varying the supplied sound speed, temperature, salinity, currents, attenuation
and reflection coefficients. Temperature and salinity do not automatically
change sound speed. Both reflection values are power coefficients that the
user supplies for the chosen surface and bottom conditions.

## Time-varying receiver noise in INET

[Spatial noise sources](../NOISE.md) can be combined with this schedule.
Their positions and half-power radii are configured separately from the
prepared noise file.

`AcousticBackgroundNoise.scaleSchedule` accepts time and multiplier pairs,
starting at zero. The analytical spectrum is multiplied by the most recent
factor. The noise function preserves transitions that occur during a
listening interval. An empty schedule retains the original stationary model.
For example, the following raises background power by 1000 between 3 s and
6 s.

```ini
*.acousticMedium.backgroundNoise.typename = "AcousticBackgroundNoise"
*.acousticMedium.backgroundNoise.scaleSchedule = "0 1 3 1000 6 1"
```

Convert the prepared noise file using a known reference power integrated
over the receiver's band.

```sh
python3 noise_schedule.py /tmp/environment-replay/noise.csv --reference-w 1e-12
```

Use the printed INI entries with the same shipping and wind settings used
to calculate the reference. The conversion assumes the noise retains the
analytical spectrum's shape. The input powers and reference must share
bandwidth and power conventions. This is a uniform isotropic field, so it
does not model location-dependent shipping.

A seed-zero tutorial Step1 check delivered all three packets with a constant
factor of one. Raising the factor to `1e15` from 3 to 6 s caused the middle
packet to be lost. Both release and debug libraries produced 3/3 and 2/3.
The multiplier is an exaggerated test stimulus and is not an ocean noise
estimate.

## Reuse a qualified BELLHOP dataset

```sh
python3 bellhop_cache.py /path/to/generated-moving-request.json /tmp/bellhop-cache \
  --solver /absolute/path/to/qualified/bellhop.exe
```

The command prints the validated `playback` directory for the imported
channel. The key covers the request, qualified executable and generator
scripts. The existing generator verifies pinned tracks before lookup. A hit
is revalidated with the existing bundle verifier and its request and solver
provenance checked. The exact qualified solver remains necessary on a hit.
An unavailable or unqualified executable is rejected. Cache tests use a
mock solver and verifier. A real cache generation requires the separately
qualified external executable described in the
[BELLHOP workflow](../../../examples/acousticchannels/README.md).

## Explore motion, noise and optical fallback

`link_study.py` examines the same sample file before preparing an INET replay.
It outputs sampled received power-to-noise ratio, an approximate narrowband
Doppler shift, delay spread in symbol times and a bearer recommendation.

```sh
python3 link_study.py example.json /tmp/link-study.json --bitrate 10 \
  --frequency 15000 --transmit-w 1 --snr-threshold 10 --max-age 5
python3 -m unittest -v test_link_study test_prepare
```

The acoustic feasibility rule compares the specified linear SNR threshold
and requires RMS delay spread of at most one symbol. It does not predict
packet errors or equalizer performance. Doppler is the first-order
`-frequency * radialSpeed / soundSpeed` approximation. Radial speed comes
from consecutive sampled ranges, with sound speed from the deeper endpoint's
layer. A positive radial speed indicates separation. Transmit power and
receiver noise are comparable only when they use the same power reference
as the replay gain.

The optical choice requires availability at the current and next sample.
The next sample stands in for a perfect one-interval forecast. It is not
available to an actual online controller unless supplied independently.
The acoustic fallback is chosen only if the analytical feasibility rule
passes. These results are planning diagnostics and do not alter the INET
PHY, noise model, MAC, modem state or battery. Sampled occlusion, currents,
power and thresholds remain scenario inputs. The output must be given a new
path and can be compared with the simulation captures produced using
`prepare.py`.

```mermaid
flowchart LR
    A["🌊 Sampled environment"] --> B["🔊 Ray delay and noise"]
    A --> C["💡 Optical geometry"]
    B --> D["Acoustic feasibility"]
    C --> E["One-sample forecast"]
    D --> F["Bearer recommendation"]
    E --> F
    A --> G["INET replay preparation"]
```

## Negotiation and magnetic induction estimates

For native packet experiments see [optical probes with acoustic fallback](../../underwateroptical/HYBRID.md)
and [coaxial magnetic induction](../INDUCTION.md).

```sh
python3 hybrid.py negotiate /tmp/link-study.json --setup-s 2
python3 hybrid.py induction --tx-radius-m 1 --rx-radius-m 0.01 \
  --distance-m 2 --tx-turns 1 --rx-turns 1 --frequency-hz 1000 \
  --current-rms-a 1 --load-ohm 10
```

The negotiation calculation starts setup when an optical link becomes
available. It selects optical only when a later sample is still available
and the setup time has elapsed. A loss resets setup. Until it completes,
the decision uses acoustic when feasible. Detection is sampled and no
message exchange, energy use or INET MAC state is represented.

The induction calculation uses the axial field of a circular transmitting
loop, a small coaxial receiving loop and an ideal resistive load. The receiver
loop radius must be at most one tenth of the distance from the source loop
to the field point. The estimate ignores conductive-medium attenuation,
coil impedance, matching losses, noise and other orientations. The result is
an ideal open-circuit voltage and illustrative load power. It is not a
magnetic modem or a prediction of achievable range.
