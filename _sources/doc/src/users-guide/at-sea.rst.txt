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

The buoy divides the journey into two links. For the journey to shore
we can use marine very high frequency (VHF) radio as long as the coast
station lies within range. The same radio would be a poor choice for
the submerged instrument. Seawater conducts electricity, so a VHF
signal loses much of its power over a short distance underwater.

.. _what-happens-above-the-surface:

Consider how the buoy in :doc:`Chapter 1 <network-at-sea>` passes a
reading from one link to the other. The instrument drives an acoustic
**transducer**, which converts an electrical signal into pressure waves
in the water. The hydrophone beneath the buoy performs the reverse
conversion. Once the buoy has decoded the reading, it can put the same
data into a new radio frame for the journey to shore. Each link has
its own transmission rate and its own rules for when a sender may
transmit.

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

If the instrument is attached to the buoy's mooring, a data cable
can run alongside the line. A permanent connection may justify the
cost of installation when the laboratory needs continuous access.
In our example, however, the instrument and buoy are 20 m apart on
the chart. Suppose we want to retrieve either one for servicing
without disturbing the other. That gives us a reason to consider a
wireless link.

The choice between sound and light depends in part on how the buoy
moves. An acoustic transmitter can send sound in many directions,
so the buoy can drift some distance and still receive the signal.
Sound travels slowly, though. At the 1,500 m/s assumed here, each
1.5 km adds a second of travel time.

An optical transmitter can concentrate its power in a narrow beam
and send data rapidly to a nearby receiver. Suspended particles
scatter the light, and a passing wave can tilt the receiver away
from the beam. Widening the beam makes pointing less critical but
spreads the same power over a larger area.

The two methods can also complement each other. A hybrid system
can use sound to arrange a rendezvous and light to transfer data.
The `Woods Hole hybrid modem demonstration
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

The travel time tells us when to expect the sound. To decide whether
the receiver can detect it, we also need the power that reaches the
receiver. Two processes reduce that power. **Spreading** distributes
the energy over an expanding wavefront, so a receiver of fixed area
intercepts a smaller share. **Absorption** converts some of the sound
energy into heat.

Measuring a loss
~~~~~~~~~~~~~~~~

Suppose spreading leaves one tenth of the original power and absorption
leaves one tenth of what remains. The receiver gets one hundredth of
the original power. We can express the same calculation in **decibels**
(dB) by defining the loss between two points as

.. math::

   A_{\mathrm{dB}} = 10\log_{10}\left(\frac{P_{\mathrm{in}}}{P_{\mathrm{out}}}\right).

Each tenfold reduction costs 10 dB. Because the logarithm turns a
product into a sum, we can add the two losses to obtain 20 dB.

To describe a power level we need a reference. A level in **dBm** uses
1 mW as its reference, so 1 mW corresponds to 0 dBm and 0.1 mW to
−10 dBm. If we start at −10 dBm and lose 20 dB, we end at −30 dBm,
or 0.001 mW. The minus sign tells us that the power is below 1 mW.

How much loss can the link tolerate?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Apply the simplified acoustic model from :doc:`Chapter 14 <acoustic-loss>`
to our 25 m path. Take the power at 1 m as the starting point. For
this example, assume a spreading factor of 1.5 and a frequency of
12 kHz, at which the model gives about 1.645 dB of absorption per
kilometre.

* **Spreading** depends on the ratio of the two distances. It costs
  :math:`10\times 1.5\times\log_{10}(25/1)\approx 20.97` dB.
* **Absorption** depends on the extra distance travelled. The 24 m
  beyond the reference contribute :math:`1.645\times 0.024\approx 0.04` dB.

The combined loss is **21.01 dB**. If the receiver would measure
−40 dBm at 1 m, it should measure −40 − 21.01 = **−61.01 dBm** at
25 m. Is that enough?

In this model the receiver attempts reception only when the signal
meets a minimum power requirement, its **sensitivity**. The difference
between received power and sensitivity is the **power margin**. For a
receiver with a sensitivity of −90 dBm the margin is
−61.01 − (−90) = **28.99 dB**. That is how much additional loss the
link can tolerate before it reaches the threshold.

Now increase the slant range to 1 km. Spreading costs 45 dB and
absorption over the 999 m beyond the reference costs about 1.64 dB.
The received power falls to −40 − 46.64 = **−86.64 dBm**. Compare
two receivers at that distance.

* The original receiver still has a margin of −86.64 − (−90) =
  **3.36 dB**. It will attempt reception.
* A receiver with a sensitivity of −80 dBm has a margin of
  −86.64 − (−80) = **−6.64 dB**. It needs a signal 10 dB stronger
  than the original receiver requires, so it will miss this packet.

What happens if we double the range from 1 km to 2 km?
Spreading adds about 4.52 dB of loss and absorption adds another
1.64 dB. The extra 6.16 dB exceeds the original receiver's remaining
margin. At about −92.80 dBm the signal falls below both thresholds.
Doubling the range has changed whether a packet can arrive at all.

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

Return to the 25 m link. Even if the signal is strong enough, the
buoy must receive the whole frame before it can forward the reading.
The modem first sends a **preamble**, a known signal that helps the
receiver detect the transmission and synchronize with it. It then
sends the bits of the frame, including the headers that accompany
the application data.

In the :doc:`first acoustic experiment <ch-maritime>` the preamble
lasts 100 ms, six times as long as sound takes to cross the water.
A higher bit rate shortens the time spent sending the frame bits.
It leaves the fixed preamble and travel time unchanged.

A shorter transmission can also save battery energy. To calculate
the saving, we need to know what the modem does with the time it
gains. A modem that goes back to listening still draws power. Over
a long interval between readings, listening can account for most
of the energy drawn from the battery.

Energy between readings
~~~~~~~~~~~~~~~~~~~~~~~

To isolate the cost of listening and transmitting, we need a path
on which both light and sound can deliver the same readings. For
this comparison we will use Step 3 of the :doc:`maritime tutorial
</tutorials/maritime/doc/index>`. You can run it independently of
Steps 1 and 2, which we will use in the next chapter.

The two stations are now 10 m apart. Their modems face each other
at a depth of 5 m, so the optical beam stays aligned. Each station
keeps both modems powered throughout the 18 s experiment. First
consider just the sensor battery.

Start with the energy the sensor would draw if it sent nothing.
Power in watts multiplied by time in seconds gives energy in joules.
The optical receiver draws 0.05 W while idle and the acoustic receiver
draws 0.10 W. Over 18 s, listening alone would cost
:math:`(0.05 + 0.10)\times 18 = 2.70` J.

Now send a single reading. In this experiment both modems send
96 bytes, or 768 bits. The two transmissions differ in duration and
in the power drawn from the battery.

* **Sound.** At 10,000 bit/s the bits take 76.8 ms. With the 100 ms
  preamble, the acoustic modem draws 10 W for 0.1768 s. Our listening
  calculation already allowed 0.10 W for that interval, so the extra
  energy is :math:`(10-0.10)\times 0.1768=1.75032` J.
* **Light.** At 1,000,000 bit/s the same bits take 0.000768 s. The
  optical model adds no separate preamble time. The modem draws
  2.5 W in place of its idle 0.05 W, so the extra energy is
  :math:`(2.5-0.05)\times 0.000768\approx 0.00188` J.

Compare two ways of delivering three readings. If we send all three
by sound, we pay the listening cost once and the acoustic increment
three times. In a hybrid schedule we send the first two by light and
the third by sound.

.. math::

   \begin{aligned}
   E_{\mathrm{sound}} &= 2.70 + 3(1.75032) = 7.95096\ \mathrm{J}, \\
   E_{\mathrm{hybrid}} &\approx 2.70 + 2(0.00188) + 1.75032
                         \approx 4.454\ \mathrm{J}.
   \end{aligned}

Would a more efficient optical transmitter make much difference?
Even eliminating the extra cost of both optical bursts would save
less than 0.004 J. The **2.70 J** we allowed for listening now
accounts for more than half the total.

.. _the-sensor-and-buoy-in-ardora:

Try the choices in ARDORA
-------------------------

The sensor chooses a link using estimates of delivery probability
and energy per attempt. We can check the consequences of that choice
by measuring the energy drawn from each battery. Compare three runs
in which the sensor takes readings at 1, 4 and 7 s.

* In ``Step3``, light is available for the first six seconds. The
  sensor chooses light for the first two readings and uses sound
  for the third.
* In ``acoustic``, the optical link becomes available only after the
  run ends. The sensor sends all three readings by sound while the
  optical modem continues to draw power.
* In ``matched``, the sensor follows the original hybrid schedule.
  We change how much power the optical receiver draws when it senses
  a busy channel, setting it equal to the idle listening power.

Start a fresh Bash shell at the ARDORA root with a :doc:`release
build </install>`. The commands below count distinct readings at
shore and multiply each battery's average power by 18 s to obtain
the energy in joules.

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

The sensor totals agree with our calculation. The buoy presents a
puzzle. Its two idle receivers draw the same power as the sensor's,
so listening for 18 s would cost 2.70 J. **How did the buoy receive
three readings on just 1.97 J?**

Inspect ``receptionState:vector`` on the buoy's optical radio,
``buoy.wlan[0].radio``. Between the two optical bursts and after the
second one, the model reports the receiver as busy. INET assigns
5 mW to this state by default, while the tutorial assigns 50 mW to
idle listening. For nearly 17 s our calculation therefore counted
45 mW more than the model drew.

If this explains the discrepancy, raising the busy power to 50 mW
should increase the buoy's consumption by about 0.045 × 17 = **0.765 J**.
The ``matched`` run gives 2.73551 − 1.97058 = **0.76493 J**. In the
acoustic run the optical receiver stays idle, so the busy power
setting has no effect.

The distinction matters when deciding which battery to size. At
the buoy, changing one power setting reduces the apparent saving
from 0.8355 J to 0.0706 J. At the sensor the hybrid schedule saves
3.497 J in either case. See :doc:`Step 3 </tutorials/maritime/doc/index>`
for why the time average includes more listening time than the last
battery sample.

Check your choice
-----------------

1. Divide the sensor energy in each run by the number of distinct
   readings received at shore. Which schedule would you choose to
   extend the life of the sensor battery?
2. Suppose a vehicle must spend an additional 5 J manoeuvring into
   alignment for the two optical bursts. Count the energy of the
   vehicle, sensor and buoy together. Does the same choice still
   save energy over those 18 s?
3. Return to the original 25 m diagonal. What would you need to check
   before recommending the hybrid schedule there?

**Check your reasoning.** The hybrid schedule costs the sensor about
1.48 J per delivered reading, compared with 2.65 J for sound alone.
Adding the buoy's saving to the sensor's gives about 4.33 J over the
run, or 3.57 J with equal busy and idle power. Neither covers 5 J of
extra propulsion.

The 10 m experiment kept both modems aligned in one set of water
conditions. Before relying on light at 25 m, check how much of the
beam reaches the receiver as the buoy moves and whether that power
is sufficient after attenuation in the water.

For the original site, sound remains a candidate. We know that the
leading edge of a pulse can cross the 25 m path in 16.7 ms. To check
the one-minute deadline we need the time at which the laboratory has
the whole reading. In :doc:`Chapter 4 <ch-maritime>` we will predict
the arrival of a complete packet and measure how much time we can save.
