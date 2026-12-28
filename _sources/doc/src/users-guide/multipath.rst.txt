15. Refraction, reflection and multipath
========================================

.. image:: ../chapter-art/users-guide/multipath.webp
   :class: chapter-art
   :width: 100%
   :alt: A direct sound path and a longer surface reflection connect two underwater instruments.

A transmitter can send one pulse while a hydrophone hears several
arrivals. In :doc:`Chapter 13 <water-column>` the speed of sound
varied with depth, bending the path by refraction. Here we hold
the speed constant and add a single reflection. How far behind
the direct pulse will the echo arrive? Will it make the received
signal stronger at every frequency?

One pulse, two paths
--------------------

.. figure:: /showcases/underwater/bellhop/doc/bellhop.svg
   :width: 100%
   :alt: A 150 m direct path between two instruments at 10 m depth and a longer path reflected once at the surface.

   Imagine folding the line from the mirror source down along the
   waterline. The fold gives the reflection point. The two parts
   of the orange path have the same total length as the straight
   line from the mirror source to the hydrophone.

Use the same mirror construction as for the :doc:`radio path <reception>`.
Here the reflecting surface sits above both devices. Reflect the source
upwards through the surface and measure from the image to the hydrophone.
The construction gives path length for a flat surface and constant sound
speed. The strength of the reflected wave is a separate question.

The imaginary source is 20 m above the receiver. Its distance to
the receiver is :math:`\sqrt{150^2+20^2}=151.327` m. The reflected
pulse travels just 1.327 m farther. Its **excess delay** relative
to the direct pulse is about **0.885 ms**.

At an assumed sound speed of 1,500 m/s, the direct 150 m path takes
100 ms. Which time matters? That 100 ms determines when the first energy can
reach the receiver. The 0.885 ms tells you how far one copy of
the signal trails the other. At 100 symbols/s that is less than a
tenth of a symbol. At 1,000 symbols/s the delay is nearly one symbol
period, so an echo can overlap the next symbol. The resulting
**intersymbol interference** also depends on the pulse shape and echo
strength. A link can therefore have ample received power and still suffer
decoding errors. A modem
may estimate the channel and equalize the received signal. Its success
depends on the echo amplitudes, delays and how fast they change.

An echo seen in frequency
--------------------------

The same two paths also explain why moving the carrier a little can
change reception. A sinusoid completes :math:`f\Delta\tau` cycles in
the extra travel time :math:`\Delta\tau`. Increase the frequency by
:math:`1/\Delta\tau` and the relative phase makes one complete turn.
Reinforcement and cancellation repeat roughly every **1,130 Hz** in
this example.

.. figure:: maritime/echo-spectrum.svg
   :width: 100%
   :alt: With an inverted echo half as strong in pressure, received power oscillates between 0.25 and 2.25 times direct power. Two adjacent minima are about 1130 Hz apart.

   Follow the dashed line for the direct path alone. The extra path
   sometimes reduces the total power below that line. A second path
   can help one part of a modem's band and hurt another.

For this sketch, give the echo half the direct pressure amplitude
and invert its sign at the surface. Air offers much less resistance
to acoustic motion than water. In the ideal limit the sound pressure
at the surface vanishes, so the reflected pressure there must cancel
the incident pressure. At the hydrophone the extra travel introduces
another phase change. Relative to the direct wave, the received
power is

.. math::

   \left|1-0.5\,e^{-j2\pi f\Delta\tau}\right|^2
   = 1.25 - \cos(2\pi f\Delta\tau).

At a minimum, the two pressures subtract and the power ratio is
:math:`(1-0.5)^2=0.25`. At a maximum it is :math:`(1+0.5)^2=2.25`.
The half-amplitude echo is a teaching choice. A rough surface, a
moving boat and reflections from sediment would all change the curve.
Try moving both instruments deeper in the :ref:`echo experiment
<maritime-explorer-echo>`. Predict which way the minima will move
before touching the slider.


At 20 m depth the mirror source is 40 m above the receiver. The
reflected path grows to about 155.24 m, while the direct path
stays at 150 m. The excess delay increases to 3.49 ms, so the
spacing of the minima falls to about **286 Hz**.
Turn the reflected amplitude down to zero. The geometric delay
survives, but you can no longer infer it from a ripple in received power.

.. raw:: html
   :file: ../instruments/echo.html

Check your calculation
----------------------

If an echo arrives 2 ms after the direct path, what is the spacing of
successive frequency-response minima in a fixed two-path channel?
The spacing is :math:`1/0.002 = 500` Hz. Their depth depends on the
relative amplitudes and phase, not delay alone. A moving surface can
change these values during a packet. Compare the direct and surface
paths in the :doc:`BELLHOP exercise
</showcases/underwater/bellhop/doc/index>`. The replay summarizes
arrivals and does not synthesize an equalized modem waveform. Next,
calculate the competing energy in :doc:`Chapter 16 <ocean-noise>`.
