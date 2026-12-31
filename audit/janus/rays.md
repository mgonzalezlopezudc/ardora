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

Both modes omit refraction, roughness, multiple bounces and frequency
dependence of reflection. Endpoints must lie on the water side of each
enabled boundary. A reflected leading edge earlier than the direct one
invalidates this approximation.

[JanusSampleRays_1](../../tests/unit/JanusSampleRays_1.test) checks image
geometry, radial motion, accelerated endpoints, evolving surface bounce times
and invalid inputs. [JanusAutonomous](../../tests/protocol/janus/JanusAutonomous.test)
checks the moving image delay and scale, the seabed tail and delivery.
