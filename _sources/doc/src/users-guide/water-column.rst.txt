.. _underwater-sound-propagation:

13. The physical properties of seawater
=======================================

.. image:: ../chapter-art/users-guide/water-column.webp
   :class: chapter-art
   :width: 100%
   :alt: Two submerged instruments beneath boats are linked by a direct path and a longer path reflected from the surface.

Two boats lower instruments into the water. A pulse from one can
reach the other directly or bounce off the surface. Can the direct
path curve even if both boats hold still?

A **water column** extends from the surface to the seabed. Temperature,
salinity (the amount of dissolved salt) and pressure can change with
depth. All three affect sound speed. A change in sound speed can bend
the path even in still water. A current can also carry a drifting
instrument away from its original position.

When the water itself bends the path
-------------------------------------

A survey may measure temperature, salinity and pressure at successive depths
to estimate how sound speed changes through that column. The resulting
curve is a **sound-speed profile**.

The bending of a sound path is called **refraction**. Imagine a
wavefront entering a slower layer at an angle. The part that enters
first falls behind. The wavefront turns and the direction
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


Depth-dependent sound speed, ocean currents and Doppler
--------------------------------------------------------

A **thermocline** is a layer in which temperature changes rapidly
with depth. In the calculator below, the gradient describes how
**sound speed** changes across that layer. A gradient of −0.08 per
second means a drop of 0.08 m/s for each metre of depth. Over 200 m
the linear profile falls from 1,520 to 1,504 m/s. The Munk profile
illustrates the speed minimum of a deep sound channel. See
`NOAA's explanation of the ocean sound channel
<https://oceanservice.noaa.gov/facts/sound.html>`_.

A straight-path timing model answers a narrower question. If half a path
crosses slower water and half crosses faster water, add the two travel
times. Averaging the speeds first would give too little weight to the
time spent in slower water. Integrating reciprocal speed along the
straight segment follows this principle without tracing bent rays.

Now hold the source stationary in still water and move the receiver
towards it. The receiver meets successive wave crests a little sooner,
so the frequency it hears increases. This **Doppler shift** depends on
the component of velocity along the line between the two nodes.
This is the **radial velocity**. At 12 kHz, a closing speed of 2.5 m/s
with sound travelling at 1,500 m/s gives a shift of
:math:`12{,}000 \times 2.5/1{,}500 = 20` Hz. A receiver moving
sideways at the same speed has zero shift at that instant.

Try this calculation in the panel. Set the depth to **250 m** and
leave the gradient at −0.08 per second. The linear profile now gives
1,500 m/s. Reverse the radial velocity from +2.5 to −2.5 m/s. The
shift changes from +20 to −20 Hz. The panel uses the optional
Doppler loss from :ned:`AcousticPathLoss`. Divide the shift by the
selected 20 Hz tolerance to get a ratio :math:`x`. The fraction of
power retained is :math:`1/(1+x^2)`. For either sign this leaves
half the power, a loss of about 3 dB. The panel uses the local
sound speed. In a simulation check the configured propagation speed
and whether ``enableDopplerPenalty`` is on.

Now set the radial velocity to zero. A cross-current can still
carry the receiver sideways. With the default surface current of
0.50 m/s and decay depth of 50 m, the panel gives about 0.184 m/s
at 50 m depth. A freely drifting instrument at that depth would
move about 11 m in a minute. The panel lets you change current and
radial velocity independently.

.. raw:: html
   :file: ../instruments/ocean.html

Check your understanding
------------------------

Two equal 750 m segments have sound speeds 1,500 and 1,400 m/s.
How long does the straight path take? The sum is 0.500 + 0.536,
or about 1.036 s. Dividing 1,500 m by the mean speed gives 1.034 s.
A bent path would need its own geometry and cannot be inferred from
these two segment speeds alone.

What will the receiver hear?
----------------------------

.. _one-pulse-two-paths:
.. _an-echo-seen-in-frequency:

Return to the two boats. We can now estimate when sound arrives.
To decide whether the receiver can detect it, first estimate
:doc:`how much power survives the journey <acoustic-loss>`.
Then ask what happens when :doc:`the surface echo arrives
alongside the direct signal <multipath>`.

.. _what-would-a-hydrophone-measure:

The instrument also hears :doc:`noise from ships, wind and waves
<ocean-noise>`. Changing frequency can affect both the loss on
the path and the noise in the listening band.

.. _modelling-the-water-column-in-ardora:

Once you know which effects could change the result, you can
:doc:`choose a model for a fixed or moving path <channel-models>`.
