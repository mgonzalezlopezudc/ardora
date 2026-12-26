Underwater sound propagation
============================

.. image:: ../chapter-art/users-guide/water-column.webp
   :class: chapter-art
   :width: 100%
   :alt: Sound travels between instruments suspended from two boats. One path goes straight across and the other reflects off the surface.

Lower a transmitter from one boat and an underwater microphone, called a
hydrophone, from another. Both devices are 10 m below the surface. The boats
are 150 m apart. Send one short pulse. At 1,500 m/s it should arrive after 100
ms. A second peak appears less than a millisecond later. Did the transmitter
fire twice?

Before checking the transmitter, look up. The flat surface of the water
gives the pulse another way to reach the hydrophone. The extra path is
barely longer than a metre.

Calculate that detour. The same number explains the second peak in time and
a series of dips in the frequency response. Then let sound speed vary with
depth and decide which effects your ARDORA channel needs.

One pulse, two paths
--------------------

.. figure:: /showcases/underwater/bellhop/doc/bellhop.svg
   :width: 100%
   :alt: A 150 m direct path between two instruments at 10 m depth and a longer path reflected once at the surface.

   Imagine folding the line from the mirror source down along the
   waterline. The fold gives the reflection point. The two parts
   of the orange path have the same total length as the straight
   line from the mirror source to the hydrophone.

The imaginary source is 20 m above the receiver. Its distance to
the receiver is :math:`\sqrt{150^2+20^2}=151.327` m. The reflected
pulse travels just 1.327 m farther. Its **excess delay** relative
to the direct pulse is about **0.885 ms**.

Which time matters? The 100 ms determines when the first energy can
reach the other boat. The 0.885 ms tells you how far one copy of
the signal trails the other. At 100 symbols/s that is less than a
tenth of a symbol. At 1,000 symbols/s the echo of the previous symbol
lasts through much of the next one. This is how a link with ample
received power can still suffer **intersymbol interference**. A modem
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
and invert its sign at the surface. Relative to the direct wave, the
received power is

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

When the water itself bends the path
-------------------------------------

So far we assumed the sound speed was the same everywhere. A vertical
slice from surface to seabed is called the **water column**. A survey
may measure temperature, salinity and pressure at successive depths
to estimate how sound speed changes through that column. The resulting
curve is a **sound-speed profile**.

Imagine a wavefront entering a layer obliquely. The part that enters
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

What would a hydrophone measure?
--------------------------------

A hydrophone senses pressure. A modem specification may quote a
**source level** referenced to a distance of 1 m. This describes
the sound radiated in a particular direction, often inferred from
measurements farther away. The electrical power drawn from the battery
is a separate quantity. See
`how source level is defined <https://dosits.org/science/advanced-topics/source-level/>`_.

Try a one-way budget using only pressure levels. Suppose the signal at
the hydrophone has a root-mean-square pressure of 1 Pa. Relative to
1 micropascal its level is :math:`20\log_{10}(10^6)=120` dB. The
noise spectrum is flat at 60 dB relative to 1 µPa²/Hz across a
1,000 Hz receiver band.

1. Integrate the noise. The band contains 1,000 times the mean-square
   pressure in one hertz. Add :math:`10\log_{10}(1000)=30` dB to get
   90 dB relative to 1 µPa².
2. The signal level expressed as mean-square pressure has the same
   numerical value, since :math:`10\log_{10}((10^6)^2)=120`.
   Subtract the band noise to get **30 dB signal-to-noise ratio**.
3. Double the listening bandwidth while keeping all the original
   signal in the band and admitting only extra noise. The ratio falls
   to about **27 dB**. A wider band can support faster signalling, but
   the receiver pays for listening to it.

These are assumed levels. To compare with ARDORA's watts you need the
model's pressure-to-power convention. An acoustic pressure level in dB
cannot be read as dBm. The :doc:`next chapter <ch-acoustic>` follows
the conversion and replaces the flat noise with a frequency-dependent
spectrum.

Modelling the water column in ARDORA
------------------------------------

* **When can a reply arrive?** Begin with slant range and a constant
  speed. If depth matters, add travel times along the path through
  the measured or assumed profile.
* **Could a surface echo explain a later arrival?** Compare a direct
  path with one reflected path in :ned:`AcousticSspPropagation`. Each
  run chooses one path. Adding their received powers would lose the
  phase relationship in the sketch above.
* **How does a particular site affect the link?** The
  :doc:`BELLHOP exercise </showcases/underwater/bellhop/doc/index>`
  uses a ray model to prepare channel data. Inspect the first arrival,
  effective gain and spread of arrival times separately. A packet
  replay cannot tell you whether a particular equalizer could undo
  the interference.

For a controlled comparison, run ``AnalyticFixedReplay`` and
``GeneratedFixedReplay`` with ``generated.ini`` in
``showcases/acousticmobilereplay``. Check the path lengths against
the triangle above before you compare gain. If the first arrival
agrees but the gain differs, inspect the strength and phase of the
other arrivals in the channel data.

Keep the two boats in mind when reading :doc:`ch-acoustic`. The
example there also spans 150 m, this time vertically. It shares the
direct travel time. The surface-reflection geometry has changed.
