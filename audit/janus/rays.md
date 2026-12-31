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

The model holds direction, velocity and spreading constant within a
frame. It omits refraction, roughness, multiple bounces and frequency
dependence of reflection. Endpoints must lie on the water side of each
enabled boundary. A reflected leading edge earlier than the direct one
invalidates this approximation.

[JanusSampleRays_1](../../tests/unit/JanusSampleRays_1.test) checks image
geometry, radial motion and invalid inputs. [JanusAutonomous](../../tests/protocol/janus/JanusAutonomous.test)
checks the moving image delay and scale, the seabed tail and delivery.
