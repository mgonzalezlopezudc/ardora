.. _received-power-and-packet-reception:

5. Radio propagation over the sea
=================================

.. image:: ../chapter-art/users-guide/reception.webp
   :class: chapter-art
   :width: 100%
   :alt: A tug’s radio signal reaches a buoy along two paths, one direct and one reflected off a wave.

Suppose the buoy in the :doc:`gateway experiment <ch-maritime>` hears
the beginning of an acoustic frame at the expected time. Which part of
our calculation can we trust? We have evidence for the travel time of
the leading edge. We still need the rest of the frame.

Imagine a ship and a submerged instrument each a kilometre from the
buoy. They transmit simultaneously, the ship by radio and the instrument
by sound. The first radio energy arrives after about 3.3 microseconds.
The first acoustic energy takes about 0.67 seconds. The two signals
reach separate receivers. Either message could be the only one the
buoy decodes.

For each receiver we need to answer three questions. How much power
arrives along the available paths? How much of it belongs to competing
transmissions? Which part of the frame does the interference affect?
We will work out the first answer for a smooth sea and then use two
different interference timings to test the other two.

How can a second path weaken the signal?
-----------------------------------------

For this calculation move the receiver to a 20 m mast on shore, still
one kilometre away. The ship's antenna is 5 m above the water.
One wave reaches the mast directly. Another reflects from the sea.
To measure the reflected path, imagine a second transmitter
5 m **below** the surface. The straight line from that image to the
receiver crosses the surface at the reflection point.

.. figure:: /showcases/wireless/maritimepropagation/doc/figures/paths.svg
   :width: 100%
   :alt: At one kilometre the direct ray alone supplies 21.68 nW. With a sea reflection the same receiver gets 6.92 nW.

   Look at the bars before counting paths. Adding the sea reflection
   leaves less than a third of the original power. The vertical scale
   of the drawing exaggerates the antenna heights.

The two paths span the same horizontal kilometre. Their vertical spans
are 15 and 25 m. Subtract the two hypotenuses and you get only 20 cm
of extra travel.

.. math::

   \Delta d = \sqrt{1000^2+25^2} - \sqrt{1000^2+15^2}
            \simeq 0.20\ \mathrm{m}.

At 162 MHz the wavelength in air is about 1.85 m. The extra path
alone therefore shifts the phase by about 39 degrees.
Reflection itself can also change the phase. The receiver adds the
two electric fields, so a reflected wave nearly opposite in phase can
cancel much of the direct wave.

To calculate the combination, represent each field as a complex number
whose magnitude is the field amplitude and whose angle is its phase.
Take the direct field as the reference and write the reflected field as
:math:`a e^{j\phi}` times that field. Here :math:`a` is the reflected
amplitude relative to the direct amplitude and :math:`\phi` includes
both the extra travel and the phase change on reflection. The combined
power relative to the direct path alone is

.. math::

   \frac{P}{P_{\rm direct}}=|1+a e^{j\phi}|^2
       =1+a^2+2a\cos\phi.

For a separate pencil-and-paper example, let :math:`a=0.8` and
:math:`\phi=140^\circ`. The power ratio is about 0.414, or
:math:`10\log_{10}(0.414)=-3.83` dB. Adding the two powers would
instead give 1.64 and miss the cancellation. If the two fields were
in phase, the ratio would be 3.24. Field amplitudes add coherently
here because both paths carry the same transmission. Independent
interferers are accounted for as powers when evaluating SNIR.

The 39 degrees above accounts only for travel. It is not the full
:math:`\phi`, so it cannot reproduce the plotted 6.92 nW on its own.
The model calculates a complex reflection coefficient from frequency,
polarization and the surface's electrical properties. Its flat,
smooth surface and single reflected ray do not represent waves,
shoreline obstacles or changing antenna orientation. The code uses
the direct-path spreading factor for both terms. The underlying
free-space relation is described in `ITU-R P.525
<https://www.itu.int/rec/R-REC-P.525/en>`_.

This is why a change of mast height can have a surprising effect even
when the horizon is far away. The :doc:`sea reflection experiment
</showcases/wireless/maritimepropagation/doc/index>` holds the endpoints
fixed and changes only the propagation model. A moving, rough surface
would require a different experiment.

How much loss can the receiver tolerate?
----------------------------------------

A **link budget** accounts for gains and losses from transmitter to
receiver. The remaining distance in decibels above a chosen requirement
is the **margin**. Use the same reference for both levels. For example,
6.92 nW is about −51.6 dBm. If a hypothetical receiver needs −55 dBm,
that leaves 3.4 dB. An extra 4 dB of cable loss would put it 0.6 dB
below the requirement.

The same result can be checked from the transmitter. In the showcase,
1 W is 30 dBm and the antennas are isotropic, with 0 dBi gain. The
observed 6.92 nW corresponds to a total propagation loss of about
81.6 dB. With no other gains or losses, the accounting is

.. math::

   P_{\rm rx} = 30 + 0 + 0 - 81.6 = -51.6\ {\rm dBm}.

The free-space run gives about 76.6 dB of loss for the same geometry,
so the coherent reflection adds about 5.0 dB of loss in this case.
This difference is specific to the geometry and surface. The assumed
receiver requirement and cable are not settings in those runs. A real
budget must use gains and losses at consistent reference points and
compare power with a requirement for the chosen bandwidth, modulation
and error rate. A positive margin alone does not guarantee decoding.

.. figure:: margin.svg
   :width: 100%
   :alt: Power falls from −46.64 dBm to −51.60 dBm after adding reflection, then to −55.60 dBm after an illustrative cable loss. The final level is below −55 dBm.

   Read left to right in order of increasing received power. The first two
   rows show simulated powers relative to the chosen limit. The cable
   and the receiver limit are a pencil-and-paper experiment.

Would a more sensitive receiver solve every loss? Suppose two nearby
ships transmit on the same channel at once. Both reports can clear the
power requirement, but each can interfere with the other. Increasing
the gain of an ideal amplifier at the receiver boosts both signals by the
same factor. Their ratio stays the same.

Interference during a packet
----------------------------

The **Automatic Identification System (AIS)** lets ships broadcast
short reports about themselves. A receiver must synchronize with each
burst before interpreting the report. If interference covers the known
training symbols at the beginning, the receiver may have trouble finding
the timing even when the rest of the burst is clear.

In the :doc:`AIS reception experiment </showcases/ais/phy/doc/index>`,
two shore transmitters imitate competing reports. During the overlap,
the wanted burst is about 2 dB stronger. Including background noise
gives a minimum signal-to-noise-and-interference ratio (SNIR) of
about 1.83 dB. Now slide the second burst to the right.

.. figure:: /showcases/ais/phy/doc/figures/overlap.svg
   :width: 100%
   :alt: The early interferer covers all the blue training interval and most of the packet. The late interferer covers only the final 4.27 ms.

   Compare the orange intervals with the blue training symbols.
   The receiver uses those symbols to acquire timing. The last column
   is the predicted probability of a packet error in each experiment.

Both bursts reach the same minimum ratio. One spends nearly six times
as long there and also loses a clean view of the training sequence.
To isolate the cost of disturbing training alone, you would need two
equal-duration bursts of interference at different positions. These
runs tell you why the minimum alone is insufficient.

Now compare two parts of an underwater signal’s **frequency band**. Water can
absorb far more energy at the upper edge than at the lower edge. A modem that
needs the whole band can struggle even when the average signal quality
improves.

Look at both measurements in the :doc:`acoustic experiment
</showcases/acoustic/doc/index>`. Allowing absorption to vary with frequency
raises the mean signal quality while making the weakest part of the band
worse.

Receiver models in ARDORA
--------------------------

Predict what happens if a receiver reduces each burst to a single
minimum SNIR. It has thrown away the very information that distinguishes
the two cases. Test that prediction in ``showcases/ais/phy/omnetpp.ini``. The monitor has two
choices for each interference pattern.

.. code-block:: ini

   *.monitor.radio.receptionModel = ${mode="threshold","gmsk"}

In ``TrainingOverlap`` the second transmitter starts about 0.417 ms
after the first. In ``LateOverlap`` it starts 20 ms later. Compare
the two configurations with the threshold receiver first, then with
the Gaussian minimum shift keying (GMSK) model. The first comparison
tests a limit on the ratio. The second estimates packet error
probability. A single successful reception tells you the outcome of
one attempt. To compare probabilities use the values in the
:doc:`receiver experiment </showcases/ais/phy/doc/index>`.

Choose a measurement before changing the model
----------------------------------------------

A report disappears from a receiver's log. What would you measure first?

* **No burst left the ship.** Look for a missing slot or a transmitter
  already in use. Changing receiver sensitivity cannot create a burst.
* **A burst arrived but the receiver made no attempt.** Check the listening
  frequency, radio mode and minimum power for attempting reception.
* **The attempt failed.** Look at the interference during the burst
  and which part of the signal the receiver model evaluates.
* **The receiver decoded the packet.** Follow its destination address
  and age. An application can discard a perfectly decoded old reading.

Check your calculation
----------------------

A link has 20 dBm transmit power, 3 dBi gain at each antenna, 2 dB
of total cable loss and 90 dB of propagation loss. The receiver needs
at least −70 dBm. Find received power and margin. Then suppose an
interferer has the same received power as the wanted signal and ignore
noise. What is the signal-to-interference ratio?

The budget gives :math:`20+3+3-2-90=-66` dBm and a 4 dB margin.
Equal powers give a ratio of one, or 0 dB. The positive power margin
does not determine whether that interference permits decoding.

What did the lost packet cost? A missed position report can leave
a ferry hundreds of metres from its last known position. Use the
:doc:`motion calculation <chart>` to predict where it went. Next,
:doc:`horizon` asks how far out to sea a station can hear the ferry.
For the seabed instrument, follow the sound through the :doc:`water-column`.
