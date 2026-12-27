Interactive maritime physics explorer
=====================================

.. image:: ../../../doc/src/chapter-art/photorealistic/double-the-range.svg
   :alt: Follow one pulse across two distances. How much power remains when the range doubles?

Double the distance between an acoustic transmitter and a hydrophone.
How much power do you lose? If the same energy spreads over a sphere
of twice the radius, it covers four times the area. The intensity
falls by :math:`10\log_{10}4 \approx 6` dB.

Keep that answer as a reference. A real path may lose additional
energy to absorption. If absorption costs :math:`a` dB per kilometre,
doubling a 1 km path adds :math:`a` dB of absorption. Doubling a 100 m
path adds only :math:`0.1a` dB. The spreading penalty is the same in
both comparisons under the spherical assumption.

Use the first calculator to try the two distances at the same frequency.
Set the spreading factor to 2 for spherical spreading. Then restore
the default of 1.5 before continuing.
In the other eight calculators, make one prediction before moving a
control. Where a panel offers an INI fragment, transfer it only after
checking which effects the corresponding ARDORA model includes.

.. _maritime-explorer-acoustic:

1. How much sound reaches the hydrophone?
-----------------------------------------

A hydrophone converts underwater pressure variations into an electrical
signal. As a sound wave spreads, its energy reaches a larger area.
Absorption removes additional energy along the path. Both affect received
power, while distance and sound speed determine travel time.

A signal travels 25 m at 1,500 m/s in **16.7 ms**. Set the
distance to 25 m and check the delay. The :doc:`tutorial <index>`
times a complete frame as well, so the buoy's application has to
wait longer. Now move the receiver to 1,000 m. At 12 kHz and a
spreading factor of 1.5 the model predicts **46.6 dB** of loss.

The calculator evaluates absorption at the carrier frequency. It adds
ambient noise in 10 Hz bins. The entire listening band must fit
between 1 and 50 kHz. For example, at a centre frequency of 2 kHz
the widest supported band is 2 kHz. No other transmitter is active.
The signal-to-noise ratio alone cannot tell you whether a modem will
decode the frame.

**Try a different carrier.** Compare 12 and 25 kHz at 1 km,
then again at 2 km. Keep the other controls at their defaults.
Which setting gives more SNR? See :ref:`why the answer changes
with distance <ug:acoustic:carrier>`.

**Trying the settings in Step 1.** Make a copy of the tutorial INI
in the same directory. Remove the fixed ``backgroundNoise.power``
line from ``[General]`` and insert the generated settings under
``[Config Step1]``. Select that copy with ``-f``. Set the node positions
separately. The distance slider only changes the calculation here.

At the initial settings, noise alone exceeds the :ned:`AcousticReceiver`
default energy detection threshold of −85 dBm. The radio would see
a busy channel at startup. The snippet uses −50 dBm from the
:doc:`acoustic showcase </showcases/acoustic/doc/index>` as an example.
Check that the threshold stays above the noise power when you change
the band or wind. Setting it too high can hide other senders from
carrier sensing. Receiver sensitivity separately limits which signals
the modem can decode.

.. raw:: html
   :file: ../../../doc/src/instruments/acoustic.html

.. _maritime-explorer-optical:

2. How clear must the water be for light?
-----------------------------------------

Particles and dissolved substances in water scatter and absorb light. The
extinction coefficient combines these losses in this calculation. A larger
coefficient means less power survives each metre. Alignment is a separate
requirement.

Here the receiver collects a fraction of a light beam. Doubling
the range reduces that fraction and also doubles the length of
water the light has to cross. Isolate the second effect by changing
water clarity at a fixed distance.

Keep the receiver on the beam axis. At 10 m, increasing the
extinction coefficient from 0.10 to 0.60 per metre multiplies
received power by :math:`e^{-5}`, leaving less than 1% of its former
value. Watch the margin fall through zero as you reduce water clarity.
A positive margin assumes the beam still reaches the aperture.

.. raw:: html
   :file: ../../../doc/src/instruments/optical.html

.. _maritime-explorer-dbr:

3. How long can a relay or a moving vehicle wait?
-------------------------------------------------

Depth-based routing (DBR) favours a relay that has made more upward
progress toward a surface sink. Relays wait before forwarding so that a
better-positioned relay can transmit first and the others can hear it and
cancel. Propagation delay limits how quickly that cancellation can arrive.

Use the :doc:`two-relay experiment </doc/src/users-guide/relay-timing>`
to check the timer. Set the range to 150 m, the scale to 30 m and
the sound speed to 1,500 m/s. Compare progress of 100 m and 70 m.
The holds differ by 200 ms. Double the scale. How much time does
the faster relay now have to get a copy to the slower one?

Try the endpoints. With zero progress a relay declines to forward.
With progress equal to the full range it can forward immediately.
Only the second case has a zero-length timer. The sliders keep
both progress and scale within the assumed range.

The last two controls pose a separate navigation question. How far
does a vehicle travel between the first and last range measurements?
For straight motion at constant speed each endpoint is half the
total travel from the midpoint. This displacement gives a sense of
scale. Actual position error depends on the directions to the anchors.

.. raw:: html
   :file: ../../../doc/src/instruments/dbr.html

.. _maritime-explorer-vdesat:

4. Will a reading survive until the next pass?
----------------------------------------------

Elevation is the angle of a satellite above the observer’s local horizon.
A higher minimum excludes low passes or their ends, where the path through
the atmosphere and the distance to the satellite are greater.

Raise the minimum elevation. You exclude the part of the pass
closest to the horizon, shortening both the longest radio path and
the time available to send. Compare the gap between passes with the
maximum age of a reading. How much time would remain for delivery?

At the defaults, a sample taken just as one pass ends must wait
about 938 s for the next. A 900 s age limit is already too short.
Increase the limit to 960 s. How much time can the queue, uplink
and ground relay share? About 22 s. Check the
:doc:`pass diagram </doc/src/users-guide/satellite>` before changing
the elevation limit.

This estimate assumes evenly spaced satellites passing directly
overhead on a circular orbit around a spherical Earth. It uses the
elevation limit alone. Check the additional 3,000 km range limit and
bulletin timing in :doc:`/doc/src/users-guide/satellite` before treating
a visible interval as a service opportunity. Pacing limits submissions.
The receiving application can accept fewer records.

.. raw:: html
   :file: ../../../doc/src/instruments/vdesat.html

.. _maritime-explorer-mac:

5. How long is a packet exposed to collisions?
----------------------------------------------

Start with 100 bytes at 10 kbit/s. The bits occupy 80 ms, excluding
any separate preamble. A signal travelling 150 m takes 100 ms. A
sender can finish this entire burst before a peer hears its first bit.

Move the receiver in the :doc:`two-sensor timeline
</doc/src/users-guide/sharing>`. Find a case in which transmitters
take turns yet the receiver hears both signals at once.

Suppose your burst lasts one second at the receiver. Another one-second burst
starting half a second earlier overlaps the first half of yours. A burst
starting half a second later overlaps the second half. The full interval in
which a competing start can cause overlap spans two frame times.

For unslotted ALOHA the panel adds the load from all nodes. With independent
Poisson starts and an average of :math:`G` starts per frame time, the
probability of at least one competing start is :math:`1-e^{-2G}`. Periodic or
synchronised starts change that calculation. The receiver may still decode a
stronger burst during an overlap. The next two calculations answer different
questions.

* **Slotted FAMA.** How much room must one control frame have?
  Add its 250 ms budget to the one-way travel time and the guard.
  The data exchange can occupy several slots. Changing the data
  length changes the ALOHA estimate, leaving this control bound alone.
* **Tone access.** How long do peers listen before sending data?
  ARDORA fixes the contention phase at 105 ms. Its slot guard must
  be at least 205 ms. The design assumes peer flight times of 10 to
  100 ms. Increasing the slot guard cannot make a late tone arrive
  during the listening phase.

With five stations, compare the :ref:`first contention round
<ug:tone-round>` with this independent-traffic calculation.
Five assigned pilots do not imply five simultaneous senders.

.. raw:: html
   :file: ../../../doc/src/instruments/mac.html

.. _maritime-explorer-ocean:

6. How do depth and motion change the signal?
---------------------------------------------

Temperature, salinity and pressure affect sound speed in seawater. A change
in speed with depth can bend sound paths. It is different from a current,
which transports water and can move a vehicle relative to the seabed.

A sound-speed profile (SSP) describes how fast a disturbance
travels at each depth. A current moves the water itself. Change
depth to compare these two speeds, then vary the component of
vehicle velocity along the acoustic path. Only that radial component
enters the Doppler estimate here. See the
:doc:`link chapter </doc/src/users-guide/channel-models>` for the assumptions
behind the sound channel and the power penalty.

.. raw:: html
   :file: ../../../doc/src/instruments/ocean.html

.. _maritime-explorer-echo:

7. Can a second path make the signal weaker?
--------------------------------------------

A receiver can hear a direct wave and a delayed reflection of the same
transmission. Their pressure amplitudes add with a phase difference. At some
frequencies the reflection reinforces the direct wave, while at others it
partly cancels it. Power therefore need not increase when another path exists.

Two instruments hang at equal depth, 150 m apart. The sea surface
returns an inverted copy of the signal. Start at 10 m depth with
the echo at half the direct pressure amplitude, as in
:doc:`/doc/src/users-guide/multipath`. The curve gives power at
each frequency relative to the direct path alone. The dashed line
marks a ratio of one.

.. raw:: html
   :file: ../../../doc/src/instruments/echo.html

**Lower both instruments to 20 m.** The direct path stays at 150 m,
but the reflected path has farther to travel. The echo now trails by
about 3.49 ms. The minima move closer together, to about 286 Hz apart.
What happens to the power at 12 kHz on the way down?

**Turn the echo down to zero.** The curve becomes flat at one.
The geometry still predicts an extra travel time, but the second
path contributes no energy. Changing depth alone now has no effect
on this graph.

This calculation adds two pressure waves coherently. It assumes
a flat surface, a fixed amplitude ratio and a uniform speed of
1,500 m/s. It omits absorption, noise and receiver processing.
The :doc:`BELLHOP example </showcases/underwater/bellhop/doc/index>`
shows what a packet simulation can use from a ray calculation.

.. _maritime-explorer-contact:

8. How many records can leave during a visit?
---------------------------------------------

At 10 s the relay has five records. The closing instant is excluded.
Before changing the spacing, count the starts on paper. Then check
the remaining queue against :doc:`the contact exercise
</doc/src/users-guide/contacts>`. This panel counts opportunities,
so a started transfer still needs time to finish.

.. raw:: html
   :file: ../../../doc/src/instruments/contact.html

.. _maritime-explorer-freshness:

9. How long does the display stay useful?
------------------------------------------

The same three samples travel by cable or by radio. The logs are
rounded to milliseconds in :doc:`the display experiment
</doc/src/users-guide/freshness>`. Each bar combines the periods when
a reading is no older than the age limit. Try a seven-second cutoff,
then increase it. Why does the number of receipts stay constant?

.. raw:: html
   :file: ../../../doc/src/instruments/freshness.html

Test a prediction
-----------------

* Compare the first calculator with the :doc:`tutorial <index>` and
  explain why the packet arrives later than the wavefront.
* Take a :doc:`lab <labs>` from prediction through measurement, or
  use the :doc:`learning map <learning-map>` to choose a model.
