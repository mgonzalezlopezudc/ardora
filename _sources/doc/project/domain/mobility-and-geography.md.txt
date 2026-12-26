# Mobility and geographic coordinates

![For a vertical axis pointing up, a depth of 150 m corresponds to a height of minus 150 m relative to sea level.](../../src/chapter-art/photorealistic/two-signs-one-location.svg)

A sensor sits 150 m below a buoy. One file gives its position as 150 m,
another as −150 m. Both can describe the same installation. At a surface
height of zero with the vertical axis pointing up, the first number is
depth and the second is local height. Neither tells you where on Earth to
put the buoy.

For every track, record where the coordinates start, which way the axes point,
what counts as sea level and when the clock starts. Convert one known position
into simulation coordinates. Then follow the vessel through a turn. Compare
the motion of the reference point on the hull with the motion of the antenna,
which can be several metres away.

## Preserve motion at the boundaries

Inspect position and velocity at the first notification, on both sides
of a waypoint, at the final waypoint and after playback ends. State what
a query before the first sample should return. For an externally driven
segment also test a rejected update. It must leave the previous valid
segment intact.

Use `tests/module/MaritimeMobility_1.test` for staggered starts and AIS
playback, `tests/module/ExternalSegmentMobility_2.test` for invalid updates
and `tests/module/OceanCurrentMobility_1.test` for drift and waves.

## Distinguish the antenna from the vessel

When an antenna is offset from the hull, test rotation at fixed hull
position before adding translation. A one-metre forward offset changes
height under pitch. Compare a calm-water control with a full pitch cycle
and inspect both locations. A correct hull track alone cannot establish
the propagation distance between antennas.
