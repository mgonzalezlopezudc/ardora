.. _communication-above-and-below-the-waterline:

3. Choosing a communication medium
==================================

.. image:: ../chapter-art/users-guide/at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A fishing boat broadcasts its position above a seabed sensor. The radio signal stays above the waterline.

The observatory needs a seabed reading at shore. A buoy floats 20 m
horizontally from the instrument, which is 15 m below the surface.
Would you use radio, sound, light, a cable or a visiting vehicle?
Which options can you rule out from the geometry alone? For the others,
list what you would need to know about the equipment, the water and
the time at which the laboratory needs the reading.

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

   * - Medium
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

A mooring is a line and anchor that hold an instrument in place. A cable
can follow that line to a buoy, but it does not follow a freely moving
vehicle. An autonomous underwater vehicle, or **AUV**, can instead
collect readings and surface. If it visits hourly, a reading sampled just
after departure waits nearly an hour. Doubling a download rate that
already empties the queue in seconds changes that wait very little.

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

A chart shows horizontal separation, but the sound travels in three
dimensions. With 20 m horizontally and 15 m vertically, the straight
line or **slant range** is :math:`\sqrt{20^2 + 15^2} = 25` m.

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

Distance affects more than travel time. **Spreading** distributes
energy over a growing wavefront. **Absorption** removes energy along
the path. A receiver must then detect and decode the remaining signal.
The receiver in our example will only attempt reception above a
chosen threshold. A burst that clears the threshold can still be lost
to interference.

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

Suppose the received signal at the reference distance is -40 dBm in
this model. Subtracting the loss gives **-86.64 dBm** at 1 km. A
receiver with a -90 dBm sensitivity has 3.36 dB of power margin. A
-80 dBm sensitivity fails this check by 6.64 dB. These values are
illustrative model powers. An acoustic source level given in decibels
relative to a pressure needs a :doc:`conversion <ocean-noise>` before
it can enter this calculation. The reference power and spreading
factor here are assumptions.

At 2 km, the same model adds about 4.52 dB of spreading and 1.64 dB
of absorption. The predicted power falls to about -92.80 dBm, below
both thresholds. A threshold crossing can turn a longer delay into a
missing packet. Noise, interference, multipath and decoding requirements
can still prevent reception above the threshold. See :doc:`Chapter 14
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
of frame bits, what part of the wait can a faster modem remove?

Energy requires a time interval and a boundary. Power in watts multiplied
by time in seconds gives joules. Sending faster may shorten a burst, but
idle listening, receive power, retries and propulsion can dominate the
whole mission. Count successful unique readings as well as energy, so
that a failed low-energy transmission does not look like a saving.

To compare sound and light, move the two endpoints to the same depth
of 5 m, face them towards each other and separate them by 10 m. This
is the geometry of tutorial Step 3. Keep both modems powered throughout
the 18 s experiment. The sensor draws 0.05 W for idle optical listening and 0.10 W
for idle acoustic listening, or 2.70 J if both stayed idle for
the entire run. Replacing idle acoustic listening with three 0.1768 s
bursts at 10 W gives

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

Compare that decision with what the two radios actually draw in the
simulation. Read time-average power at the battery and count distinct
readings at the laboratory before comparing joules.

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

**How can the buoy use less than the 2.70 J idle baseline?** Inspect
``receptionState:vector`` on ``buoy.wlan[0].radio``. In the hybrid run
the optical receiver stays in the busy state between bursts and after
the last optical reception. INET's default busy power is 5 mW. Step 3
sets idle power to 50 mW. Nearly 17 s at that 45 mW difference accounts
for about **0.765 J**.

The third run sets optical busy power equal to idle power. The
acoustic control has no optical bursts, so changing this setting
there leaves its energy unchanged. The buoy's saving
relative to the acoustic control falls from 0.8355 J to 0.0706 J. Most
of the apparent saving at the buoy comes from the state power settings.
The sensor's saving of 3.497 J holds in both comparisons. See
:doc:`Step 3 </tutorials/maritime/doc/index>` for why the time average
includes more listening time than the last battery sample.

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

Sound remains a candidate for the diagonal link. We know the travel
time of a pulse. In :doc:`Chapter 4 <ch-maritime>` we will predict the arrival of
a complete packet and measure which part of the delay we can reduce.
