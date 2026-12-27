.. _underwater-sound-propagation:

13. The physical properties of seawater
=======================================

.. image:: ../chapter-art/users-guide/water-column.webp
   :class: chapter-art
   :width: 100%
   :alt: Two boats exchange sound through the water.

After the :doc:`maritime services <maritime-services>` above the surface,
we turn to communication through water. A water column extends from
the surface to the seabed. Temperature,
salinity and pressure change with depth and affect sound speed. A
current transports water and devices. A sound-speed gradient can bend
a sound path even in still water. The distinction matters when a vehicle
moves through water whose acoustic properties also vary.

When the water itself bends the path
-------------------------------------

A vertical slice from surface to seabed is called the **water column**. A survey
may measure temperature, salinity and pressure at successive depths
to estimate how sound speed changes through that column. The resulting
curve is a **sound-speed profile**.

The profile changes travel direction as well as travel time. This bending
is **refraction**. Imagine a wavefront entering a layer obliquely. The part that enters
slower water first falls behind. The wavefront turns and the direction
of travel bends toward lower sound speed. A succession of such small
turns gives a curved ray. A ray is a way of tracing the direction
energy travels when the wavelength is small compared with the scale
of changes in the water.

.. figure:: maritime/sound-channel.svg
   :width: 100%
   :alt: Sound speed decreases toward a minimum then increases below it. A ray launched obliquely near the minimum bends back toward that depth from above and below.

   Read the two panels at the same depth. Above the dashed line
   the slower water lies below the ray. Below the line it lies above.
   The ray bends back toward the minimum on both sides. The drawing
   exaggerates the bends and shows one possible launch direction.

In the deep ocean, cooling with depth can slow the sound at first.
Farther down, increasing pressure can dominate and speed it up again.
A minimum between these regions can guide some rays far from the
source. In shallow water a ray may hit a boundary before it has room
to turn. The bottom material, tides and seasonal mixing can then
change which paths reach the receiver. See the University of Rhode
Island's illustrated account of
`shallow-water propagation <https://dosits.org/science/advanced-topics/shallow-water-propagation/>`_.


Depth-dependent sound speed, ocean currents, and Doppler
--------------------------------------------------------

A water column can contain a **thermocline**,
a layer in which temperature changes rapidly with depth. A decrease
in temperature can slow the sound. At greater depth, rising pressure
can increase its speed again. See
`NOAA's explanation of the ocean sound channel
<https://oceanservice.noaa.gov/facts/sound.html>`_.

A straight-path timing model answers a narrower question. If half a path
crosses slower water and half crosses faster water, add the two travel
times. Averaging the speeds first would give too little weight to the
time spent in slower water. Integrating reciprocal speed along the
straight segment follows this principle without tracing bent rays.

Now let a current carry the receiver towards the source. It meets
successive wave crests a little sooner, so the frequency it hears
increases. This **Doppler shift** depends on the component of velocity
along the line between the two nodes. At 12 kHz a closing speed of
2.5 m/s in water with a sound speed of 1,500 m/s gives a shift of
about :math:`12{,}000 \times 2.5/1{,}500 = 20` Hz. A receiver moving
sideways at the same speed has zero shift at that instant.


Set the radial velocity to zero and vary depth. A current can still
carry the receiver away from its intended position even when this
instantaneous Doppler estimate vanishes. Now reverse the radial
velocity. Which changes sign, the frequency shift or the power loss?
The loss here is a receiver approximation with a symmetric response.

.. raw:: html
   :file: ../instruments/ocean.html

Check your understanding
------------------------

Two equal 750 m segments have sound speeds 1,500 and 1,400 m/s.
How long does the straight path take? The sum is 0.500 + 0.536,
or about 1.036 s. Dividing 1,500 m by the mean speed gives 1.034 s.
A bent path would need its own geometry and cannot be inferred from
these two segment speeds alone. Next, estimate loss along a specified
path in :doc:`acoustic-loss`.

What will the receiver hear?
----------------------------

.. _one-pulse-two-paths:
.. _an-echo-seen-in-frequency:

:doc:`Separate the direct pulse from its echo <multipath>`.

.. _what-would-a-hydrophone-measure:

:doc:`Compare the noise a hydrophone hears in different bands <ocean-noise>`.

.. _modelling-the-water-column-in-ardora:

:doc:`Choose a model for a fixed or moving path <channel-models>`.
