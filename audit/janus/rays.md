# JANUS direct and reflected paths

`JanusSamplePropagation` schedules a direct path by default. Enable
`surfaceReflection` for a surface image and set a nonzero
`bottomReflectionCoefficient` for a seabed image. Each signed pressure
coefficient is multiplied by direct range divided by image range.
The default surface coefficient of −1 models a pressure-release boundary.

The surface height at emission time t is `surfaceHeight` plus
`surfaceAmplitude × sin(2πt / surfacePeriod)`. The image moves vertically
at twice the surface velocity minus the source's vertical velocity.
The seabed stays at `bottomHeight`. Each path uses its own emission-time
direction and projected velocities, so its delay can change relative
to the direct path throughout the frame. The propagation event covers
the latest path end plus `tailDuration` for receiver echoes and imported
filter delays. The dimensional power envelope uses the direct path.
The sample receiver mixes the signed waveforms.

By default the model holds direction, velocity and spreading constant within a
frame. Set `continuousMotion = true` to evaluate each ray throughout the
frame. Endpoint trajectories use their emission-time positions and velocities
plus the configured constant `sourceAccelerationX/Y/Z` and
`receiverAccelerationX/Y/Z` components in m/s². Surface height is evaluated
at the estimated specular bounce time; endpoint positions are evaluated at
emission and arrival respectively. The model interpolates at least 1,024
intervals per frame and at least 64 per surface period, up to 20,000 intervals.
Time-varying propagation delay and path gain produce path-specific Doppler
and Doppler spread in the mixed samples. This is a geometric image-ray
approximation, and rapid motion or a nonmonotonic arrival map is rejected.
The dimensional sensing envelope still represents the direct path, using its
average frame scale; it does not follow instantaneous multipath power.

Both image-ray modes omit refraction, roughness, multiple bounces and frequency
dependence of reflection. Endpoints must lie on the water side of each
enabled boundary. A reflected leading edge earlier than the direct one
invalidates this approximation.

[JanusSampleRays_1](../../tests/unit/JanusSampleRays_1.test) checks image
geometry, radial motion, accelerated endpoints, evolving surface bounce times
and invalid inputs. [JanusAutonomous](../../tests/protocol/janus/JanusAutonomous.test)
checks the moving image delay and scale, the seabed tail and delivery.

## Static broadband paths

Three optional CSV inputs extend the stationary sample channel. All coordinates
use metres, with depth measured positive down from z = 0. Tables have the exact
headers shown below, finite numeric values, increasing depth or frequency,
and at most 4,096 data rows. They must cover every queried depth or transmitted
tone. The receiver interpolates linearly and rejects extrapolation.

* `soundSpeedProfile` uses `depth_m,speed_m_s`, with nonnegative depth and
  strictly increasing depths and positive sound speed in m/s. It integrates reciprocal speed along the straight
  source-to-receiver line with 1,024 midpoint intervals. This changes delay while preserving straight paths and geometric spreading.
* `frequencyAttenuation` uses `frequency_hz,attenuation_db_per_km`, with
  strictly increasing nonnegative frequencies and nonnegative power loss. For a path of length L metres
  and loss α dB/km, pressure is multiplied by 10^(−αL/20000). This is in
  addition to the dimensional medium's configured direct-path loss.
* `importedRays` uses `delay_s,frequency_hz,gain`. Group rows by strictly
  increasing absolute propagation delay and list strictly increasing positive
  frequencies within each group. Gain is a signed real pressure multiplier
  relative to the dimensional direct-path amplitude, and includes the imported
  path's spreading and absorption relative to that reference. The earliest
  delay schedules the arrival and the latest path extends its end. Static real
  gains omit complex phase, Doppler and within-tone frequency variation. Include the direct path in the file if wanted.

For example, set `*.radioMedium.propagation.importedRays = "rays.csv"` (using
the actual medium module path) and supply a file like this one.

```csv
delay_s,frequency_hz,gain
0.7,9000,1
0.7,14000,0.8
0.8,9000,-0.2
0.8,14000,-0.1
```

The profile and attenuation may be combined. Imported rays exclude both because their delay and gain already describe the imported channel.
The broadband options require stationary endpoints and reject image rays and continuous motion. Delays and added channel tail are bounded to one
million seconds. The configured `tailDuration` remains additional receiver FIR
headroom. Frequency loss and imported multipath affect sample decoding and
autonomous sample power measurements. Dimensional carrier sensing and
sensitivity retain the direct-path power. When JANUS bursts
use incompatible sample grids, the receiver instead estimates interference by
summing the energy of each delayed path, weighted by the square of its tone's
pressure gain. This incoherent approximation omits interference between paths.
The default empty filenames preserve the existing propagation behavior.
