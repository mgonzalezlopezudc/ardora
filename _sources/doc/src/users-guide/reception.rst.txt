Received power and packet reception
===================================

.. image:: ../chapter-art/users-guide/reception.webp
   :class: chapter-art
   :width: 100%
   :alt: A tug’s radio signal reaches a buoy along two paths, one direct and one reflected off a wave.

A ship sends a radio report to a buoy. At the same instant a submerged
instrument sends the buoy a reading by sound. Each signal has a kilometre
to travel. You’d happily bet on which one gets there first. Would you make
the same bet on which message the buoy can read?

You can answer the first question if you compare the **leading edges**.
The radio wave takes about 3.3 microseconds and the sound takes about
0.67 seconds. To answer the second, put yourself at the buoy. What
reaches each receiver, what else arrives with it, and how does the
receiver decide?

This chapter builds a link budget from the direct and reflected
paths. You will then compare two bursts with the same worst
interference level and see why ARDORA's choice of receiver matters.
The radio and acoustic examples use separate networks.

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
of extra travel. At 162 MHz that is about a ninth of a wavelength.
Reflection itself can also change the phase. The receiver adds the
two electric fields, so a reflected wave nearly opposite in phase can
cancel much of the direct wave.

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

Open ``showcases/ais/phy/omnetpp.ini``. The monitor has two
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

What did the lost packet cost? A missed position report can leave
a ferry hundreds of metres from its last known position. Turn to
:doc:`chart` to predict where it went. For the seabed instrument,
follow the sound through the :doc:`water-column`.
