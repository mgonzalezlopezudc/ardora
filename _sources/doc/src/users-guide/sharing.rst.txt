Sharing an underwater acoustic channel
======================================

.. image:: ../chapter-art/users-guide/sharing.webp
   :class: chapter-art
   :width: 100%
   :alt: Two seabed sensors send acoustic pulses toward the same receiver beneath a buoy.

Sensor A has been transmitting for 150 ms when sensor B checks the channel.
B hears silence and starts sending. At the buoy the two packets overlap for
a quarter of a second.

Both senders listened. Both got the right answer for the water around them.
Neither was listening at the buoy.

**Draw the arrivals at all three places.** Then move just the buoy. Use the
timing diagram to work out how much space the senders need between frames
and compare random access with an assigned schedule in ARDORA.

How long does silence last?
----------------------------

Two sensors are 300 m apart. A radio wave would cover that distance in air in
about a microsecond. Sound takes 200 ms in water. How much of a frame can the
second sensor send before it even hears the first? That interval matters when
choosing a medium access control (MAC) protocol.

.. math::

   \beta = \frac{\tau_{\text{prop}}}{T_{\text{tx}}}

Place two sensors 300 m apart with a receiver midway between them,
all at the same depth. At 1,500 m/s sound reaches the receiver in
100 ms. For a 400 ms frame the peer-to-peer ratio is 200/400 = 0.5.
For half the frame, the other sensor has no way to detect this new
transmission by listening. Even perfect detection cannot help yet.

.. figure:: maritime/underwater-mac-timeline.svg
   :width: 100%
   :alt: A transmits from 0 to 400 ms and B from 150 to 550 ms. Their arrivals at the buoy overlap from 250 to 500 ms.

   B listens at 150 ms and hears silence. A's first bit would reach B
   at 200 ms. Shift each burst by its own travel time to find the
   250 ms overlap at the buoy. A receiver model decides whether either
   frame survives.

Now move the receiver 75 m toward A. The arrival intervals become
50–450 ms and 300–700 ms. Only 150 ms overlap, although **neither
transmitter changed its behaviour**. This is why the receiver's
timeline matters in a collision study.

Move the buoy while the sensors stay put
-----------------------------------------

Keep A at the left end of a 300 m line and B at the right. The
first two bars below show the transmitters. The next two show
what the buoy hears. Try to make the frame that **left second**
reach the buoy **first**.

.. raw:: html
   :file: maritime/arrival-times.html

* **Start in the middle.** A's leading edge reaches the buoy at
  100 ms. B sends at 150 ms and reaches it at 250 ms. A finishes
  arriving at 500 ms, leaving 250 ms of overlap.
* **Move the buoy to 240 m from A.** The paths now take 160 and
  40 ms. Set B's start to 120 ms. Both frames start arriving at
  160 ms. All 400 ms overlap.
* **Send B at 100 ms.** Its leading edge arrives at 140 ms, a
  full 20 ms before A's. The overlap falls to 380 ms. The two
  sensors still know nothing of each other's decision when they
  start.
* **Send B at 400 ms.** The transmitters take turns with no gap.
  The buoy hears both signals from 440 to 560 ms. How much more
  time must B allow? Try 520 ms.

The exercise shifts whole frames at a constant sound speed. Moving
the buoy also changes received powers in a real link. Here we only
calculate *when* the waves overlap. Whether the receiver can recover
either packet is a :doc:`separate question <reception>`.

How much silence should a schedule leave?
------------------------------------------

Call the travel times to the buoy :math:`\tau_A` and :math:`\tau_B`.
After A stops transmitting, B leaves a silent interval :math:`g`
called a **guard time**. Start the clock at the end of A's transmission.
The last bit of A reaches the buoy at :math:`\tau_A`. The first bit
of B arrives at :math:`g+\tau_B`. To keep them in order without
overlap, choose

.. math::

   g \ge \max(0,\tau_A-\tau_B).

At the 240 m mark, A needs a 120 ms guard before B can send.
**Reverse the order.** A can follow B immediately because A's
signal has farther to travel. If one schedule must work in both
directions, use the larger guard. With several receivers, check
the worst difference across all of them. Allow extra time for
clock error, movement and late echoes. A full maximum flight time
is a conservative allowance for propagation alone.

A clock tells a sender when a slot begins. **Slotted ALOHA** lets
several senders try that slot. **Time division multiple access**
(TDMA) can give it to a particular sender. A guard helps with
neighbouring slots. It cannot separate two packets sent in the
same slot at the same range.

When does a collision repeat?
------------------------------

Put the buoy back at the midpoint. Let both sensors send once
every five seconds, always at the same offset within the five
seconds. If their first packets overlap by 250 ms, what happens
to the next pair? Both arrivals move right by exactly five seconds.
**Every pair overlaps**, even though each sensor transmits for
only 8% of the time.

Now imagine a large population whose attempts occur independently
at random. Count arrivals of competing bursts, each of duration
:math:`T`. If a wanted burst begins at zero, a competitor that
starts just before zero can still spoil it. So can one starting
just before :math:`T`. The vulnerable interval for competing starts
is :math:`(-T,T)`, twice the burst duration.

.. figure:: maritime/overlap-window.svg
   :width: 680px
   :alt: A wanted 400 ms burst can overlap competitors starting from just after minus 400 ms until just before plus 400 ms. A competitor ending exactly at zero does not overlap.

   Look at the left end of each blue bar. A start in the shaded
   interval gives some overlap. The bars that touch the boundary
   without sharing any time are safe in this ideal calculation.

If competing arrivals follow a Poisson process with rate :math:`\lambda`
per second, the mean count in that interval is :math:`2\lambda T`.
The chance of no arrival is :math:`e^{-2\lambda T}`. At 0.4 competing
starts per second and 0.4 s per burst, the probability of at least
one overlap is :math:`1-e^{-0.32}\approx 27\%`.

That probability describes the random example. Applying it to the
periodic pair would hide the repeated collisions. Before using the
:ref:`access calculator <maritime-explorer-mac>`, decide whether
the senders in your experiment actually choose independent times.

Testing access rules in ARDORA
------------------------------

Open ``showcases/acousticnetwork/schedule.ini``. The experiment
uses longer frames than the 400 ms bars above. Follow one reading
from each source through four configurations.

* In ``Immediate``, start with the instant each reading becomes
  ready and add its frame duration and travel time.
* In ``Sense``, ask what the sender could hear at that instant.
  Listening also changes the frame overhead in this experiment.
* In ``Slots``, round the attempt up to a slot boundary. Two
  senders can still choose the same boundary.
* In ``Assigned``, locate each source's own slot. Measure the wait
  it incurs to avoid another sender.

Run the :doc:`four schedules </showcases/underwater/scheduling/doc/index>`
and check ``packetReceived:count`` at ``sink.app[0]``. Only one
source changes its start time between the two runs of each schedule.
Predict which arrivals move before comparing the counts. Next,
:doc:`let the vehicles move <ch-underwater>` and the propagation
delays change from slot to slot.
