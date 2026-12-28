.. _communication-above-and-below-the-waterline:

3. Choosing a communication medium
==================================

.. image:: ../chapter-art/users-guide/at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A fishing boat broadcasts its position above a seabed sensor. The radio signal stays above the waterline.

The laboratory wants each temperature reading within a minute of
sampling. The instrument lies 15 m below the surface, and the buoy
is 20 m away on the chart. An underwater vehicle passes the instrument
once an hour. Could it carry the readings to shore?

Consider a sample taken just after the vehicle leaves. Even if the
next download were instantaneous, the sample would be nearly an hour
old by then. The deadline rules out relying on those visits alone.
To choose among the remaining options, we need to know how the signal
travels, whether the receiver can recover the data and how much energy
the equipment uses between readings.

.. _why-change-links-at-the-surface:

Where can each medium reach?
----------------------------

The surface divides two very different paths. Marine very high frequency
(VHF) radio can connect a vessel or buoy to a coastal station through
open air. Seawater conducts electricity and attenuates that same radio
signal rapidly, so the submerged instrument needs another path. This
observation applies to VHF in seawater. At this distance, sound, light
and a cable are all candidates for the submerged leg.

.. _what-happens-above-the-surface:

A **gateway** can bridge the two paths. For example, a buoy receives
sound through a submerged **transducer**, a device that converts
pressure waves into electrical signals, then forwards the reading by
radio through an antenna above the waves. Forwarding introduces its own
waiting time and energy cost. A radio path to shore also needs suitable
antennas and coverage, or an available satellite contact.

.. _three-ways-to-cross-the-water:

.. list-table:: Choices for carrying a reading
   :header-rows: 1
   :widths: 23 38 39

   * - Method
     - When to use it
     - What can limit it
   * - Sound
     - Separated underwater nodes
     - Travel time, noise and listening energy
   * - Light
     - Fast transfers at close range
     - Water clarity and alignment
   * - Cable
     - Fixed sites needing continuous access
     - Installation and maintenance
   * - Vehicle
     - Stored data that can wait
     - Time between visits
   * - Radio
     - Above the surface
     - Coverage and channel access

For a fixed instrument, a data cable can run along the mooring line
to the buoy. Installation and maintenance may be worthwhile if the
laboratory needs continuous access. A vehicle collecting stored data
becomes attractive if the laboratory can wait several hours. For a
one-minute deadline at a site where laying cable is impractical, we
need to examine the two underwater wireless options more closely.

At the transmitting end, an acoustic transducer converts an electrical
signal into a pressure disturbance in the water. At an assumed
1,500 m/s, sound takes one second to travel 1.5 km. Light can carry a
fast burst over a nearby path, but suspended particles scatter it and
movement can turn the receiver out of the beam. A wider beam tolerates
more pointing error while spreading the transmitted power over a larger
area. A hybrid system can use sound to arrange a rendezvous and light
to transfer data. The `Woods Hole hybrid modem demonstration
<https://www.whoi.edu/press-room/news-release/nereus-optical-modem/>`_
illustrates this idea at sea.

.. _read-a-cross-section-of-the-sea:

How long is the underwater path?
---------------------------------

The 20 m separation on the chart accounts for only part of the path.
For this calculation take the buoy's receiver to be at the surface.
The vertical separation is then 15 m. The direct distance between
the two devices, called the **slant range**, is the hypotenuse of
a right triangle, :math:`\sqrt{20^2 + 15^2} = 25` m. If the receiver
hangs below the buoy, use the difference between the two device
depths for the vertical side.

.. figure:: slant-range.svg
   :width: 100%
   :alt: A 20 m horizontal separation and a 15 m depth difference give 25 m slant range. Moving directly over the sensor leaves a 15 m vertical link.

   The cross-section is a right triangle. Even directly overhead, the
   buoy is 15 m from the sensor.

At 1,500 m/s the 25 m path takes 16.7 ms. Moving the buoy overhead
reduces the travel time to 10 ms, a saving of 6.7 ms. This straight-line
estimate does not account for sound bending as its speed changes with
depth. See :doc:`Chapter 13 <water-column>` for bending and :doc:`Chapter 15 <multipath>`
for reflected paths.

Will enough signal reach the receiver?
--------------------------------------

A travel time of 16.7 ms leaves ample time within a minute, provided
the receiver can decode the signal. As a sound wave travels, two
processes reduce the power available at the receiver. **Spreading**
distributes the energy over an expanding wavefront, so a receiver of
fixed area intercepts a smaller share. **Absorption** converts some
of the sound energy into heat.

To see how a change of range can prevent reception altogether, consider
a longer acoustic link, first at 1 km and then at 2 km. We will compare
the predicted received power with the receiver's **sensitivity**, the
minimum power at which this model will attempt reception.

Use **decibels** (dB) to compare powers. A tenfold drop in power
costs 10 dB, so a hundredfold drop costs 20 dB. In general the loss
is :math:`10\log_{10}(P_{\rm in}/P_{\rm out})`. Successive power
ratios multiply, so their losses in decibels add. A level in **dBm**
compares a power to 1 mW. For example, 0.1 mW is −10 dBm. Subtract
a 20 dB loss and the remaining power is −30 dBm, or 0.001 mW.

For an illustrative acoustic link, use the same simplified loss model
as :doc:`Chapter 14 <acoustic-loss>`. Measure distances from a 1 m reference, choose
spreading factor 1.5 and assume 12 kHz sound. At 1 km, spreading costs
:math:`10(1.5)\log_{10}(1000/1) = 45` dB. The model's absorption
coefficient is about 1.645 dB/km, adding 1.64 dB over the 999 m beyond
the reference. Total loss is approximately **46.64 dB**.

Suppose the receiver would measure −40 dBm at 1 m. Subtracting
46.64 dB gives **−86.64 dBm** at 1 km. How much more loss could
the link tolerate? Subtract the receiver's sensitivity from the
predicted power to find the **power margin**.

* At a sensitivity of −90 dBm the margin is −86.64 − (−90) = **3.36 dB**.
  The signal can lose another 3.36 dB before it reaches the threshold.
* At −80 dBm the margin is **−6.64 dB**. This receiver needs a stronger
  signal than the link supplies even at 1 km.

Doubling the range adds about 4.52 dB of spreading loss and 1.64 dB
of absorption loss. Together they exceed even the first receiver's
3.36 dB margin. At 2 km the predicted power is about −92.80 dBm,
below both thresholds. A receiver waiting twice as long for the sound
may therefore receive no packet at all.

The reference power and spreading factor are illustrative assumptions.
An acoustic source level expressed relative to a reference pressure
requires a :doc:`conversion <ocean-noise>` before it can enter this
power calculation. Even a positive margin leaves open the effects of
noise, interference and reflected signals. See :doc:`Chapter 14
<acoustic-loss>` for the loss equation and :doc:`Chapter 17 <ch-acoustic>`
for the receiver's decision.

.. _propagation-time-and-frame-duration:

What costs energy and time?
---------------------------

A bit rate tells us how quickly the modem sends frame bits, not how
quickly the application receives a reading. A preamble helps a receiver
detect and synchronize with the transmission. Headers add bits to the
application payload. Travel time, waiting and retries can add further
delay.

In the :doc:`first acoustic experiment <ch-maritime>` a 100 ms preamble
precedes every data frame. On the 25 m path the preamble alone lasts
six times as long as sound takes to cross the water. For a fixed number
of frame bits, a higher bit rate shortens the time spent sending those
bits. The fixed preamble and the travel time stay the same.

How much energy would the shorter burst save? For a device drawing
constant power, multiply watts by seconds to obtain joules. Over a
whole mission we must also include the time spent listening, receiving
and retrying. If a vehicle moves to establish the link, propulsion
may cost more than communication. For a fair comparison, specify which
devices we count, how long we observe them and how many distinct
readings reach the laboratory.

Energy between readings
~~~~~~~~~~~~~~~~~~~~~~~

Tutorial Step 3 gives us a controlled comparison. Set aside the 25 m
diagonal for now. Place the sensor and buoy modems at a depth of 5 m,
facing each other across 10 m of water. Each end has an acoustic modem
and an optical modem. We will first calculate the energy drawn by the
sensor's two modems over 18 s. Both stay powered even when only one
transmits.

The idle optical receiver draws 0.05 W and the idle acoustic receiver
draws 0.10 W. If both spent all 18 s listening, they would consume
(0.05 + 0.10) × 18 = **2.70 J**. During each acoustic transmission,
10 W replaces the acoustic receiver's idle draw of 0.10 W. Since we
already counted the idle power for every second, we add only the
difference for the duration of each burst. Three 0.1768 s bursts give

.. math::

   E = 2.70 + 3(10 - 0.10)(0.1768) = 7.95096\ \mathrm{J}.

Now let the sensor send the first two readings by light and the last
by sound. Each optical burst takes 0.000768 s at 2.5 W. Its extra
energy above idle is (2.5 − 0.05) × 0.000768 ≈ 0.00188 J. Predict
the total by adding two of these increments and one acoustic increment
to the same 2.70 J. Which cost now dominates?

Of the **4.454 J** total, the idle baseline accounts for 2.70 J,
more than the extra energy of the three transmissions combined.

.. _the-sensor-and-buoy-in-ardora:

Try the choices in ARDORA
-------------------------

Start a fresh Bash shell at the ARDORA root with a :doc:`release
build </install>`. Compare three runs of tutorial Step 3.
In the hybrid run (``Step3``), the source can choose light from 0 to
6 s. It ranks the available links using configured estimates of
delivery probability and energy per attempt. It chooses light at 1
and 4 s. At 7 s only sound is available. The control (``acoustic``)
moves the optical window beyond the run. The third run (``matched``)
keeps the hybrid schedule and changes one receiver power setting.

The estimates guide the sensor's choice. To measure the consequences,
read the simulated time-average power at each battery and multiply by
18 s. Check the number of distinct readings delivered before comparing
the energy totals.

.. code-block:: bash

   source ./setenv
   cd tutorials/maritime
   results=$(mktemp -d)
   ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/Step3"
   ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/acoustic" \
     '--*.sensor.app[0].opticalAvailability="40s 41s"'
   ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/matched" \
     '--**.wlan[0].radio.energyConsumer.receiverBusyPowerConsumption=0.05W'
   for run in Step3 acoustic matched; do
       echo "$run"
       awk '/shore.app\[0\] unique / {print "Delivered", $NF}
            /energyStorage powerConsumption:timeavg / {
                printf "%s  %.5f J\n", $2, 18 * $NF
            }' "$results/$run"/*.sca
   done

.. list-table:: Energy over 18 s, with three distinct readings delivered in each run
   :header-rows: 1

   * - Run
     - Sensor
     - Buoy
   * - Hybrid (``Step3``)
     - 4.45408 J
     - 1.97058 J
   * - Acoustic control (``acoustic``)
     - 7.95096 J
     - 2.80608 J
   * - Hybrid with equal busy and idle power (``matched``)
     - 4.45408 J
     - 2.73551 J

**How can the buoy use less than the 2.70 J idle baseline?** The
baseline assumes both receivers stay idle. Inspect the optical
receiver's state in ``receptionState:vector`` on ``buoy.wlan[0].radio``.
Between bursts and after the last optical reception the model reports
the receiver as busy. INET assigns that state a default power of 5 mW,
whereas Step 3 assigns the idle state 50 mW. For nearly 17 s the
receiver therefore draws 45 mW less than our baseline assumes.
The expected difference is about 0.045 × 17 = **0.765 J**.

The ``matched`` run tests this explanation by assigning the same power
to both states. The buoy's energy rises by 2.73551 − 1.97058 =
**0.76493 J**, almost exactly the predicted difference. The acoustic
control has no optical bursts, so its optical receiver stays idle.

Which savings survive this change? At the buoy the advantage of the
hybrid schedule falls from 0.8355 J to 0.0706 J. At the sensor it
remains 3.497 J. The distinction matters if the battery that is hardest
to replace is the one on the seabed. See :doc:`Step 3
</tutorials/maritime/doc/index>` for why the time average includes
more listening time than the last battery sample.

Check your choice
-----------------

* **Change the objective.** Divide each sensor energy by the number of
  readings delivered to shore. The hybrid costs about 1.48 J per reading
  and the control 2.65 J. Would you make the same choice if a vehicle had to spend
  an extra 5 J manoeuvring into alignment? The two underwater nodes
  together saved about 4.33 J with the original settings and 3.57 J with
  equal busy and idle power. Neither saving covers that extra cost.
* **Change the path.** Return to the original 25 m diagonal. Can you
  promise the same savings? The 10 m comparison established delivery
  with aligned modems in one set of water conditions. Check the receiver
  angle and the power after attenuation at 25 m before using those
  numbers for the observatory.

For the original site, sound remains a candidate. We know that the
leading edge of a pulse can cross the 25 m path in 16.7 ms. To check
the one-minute deadline we need the time at which the laboratory has
the whole reading. In :doc:`Chapter 4 <ch-maritime>` we will predict
the arrival of a complete packet and measure how much time we can save.
