.. _sharing-an-underwater-acoustic-channel:

21. The consequences of long propagation delays
===============================================

.. image:: ../chapter-art/users-guide/sharing.webp
   :class: chapter-art
   :width: 100%
   :alt: Two seabed sensors send acoustic pulses toward the same receiver beneath a buoy.

Sensor A has been transmitting for 150 ms when sensor B listens.
B hears silence and starts sending. At the buoy the packets overlap
for a quarter of a second. Did B's carrier-sense mechanism fail?

To answer, draw three timelines. Mark the start of A's transmission
on the first. On the second, mark when its sound reaches B. On the
third, mark when each burst reaches the buoy. A rule for sharing the
channel has to work with the second timeline even though we judge its
success on the third.

How long does silence last?
----------------------------

Two sensors are 300 m apart. A radio wave would cover that distance in air in
about a microsecond. Sound takes 200 ms in water. How much of a frame can the
second sensor send before it even hears the first? That interval matters when
choosing a medium access control (MAC) protocol.

The ratio :math:`\beta` compares propagation delay between the
senders, :math:`\tau_{\text{prop}}`, with the time to transmit
one frame, :math:`T_{\text{tx}}`.

.. math::

   \beta = \frac{\tau_{\text{prop}}}{T_{\text{tx}}}.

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
  time must B allow? At a start time of **520 ms**, B's first bit
  arrives at 560 ms, just as A's last bit arrives. The extra 120 ms
  compensates for B's shorter path.

The exercise shifts whole frames at a constant sound speed. Moving
the buoy also changes received powers in a real link. Here we only
calculate *when* the waves overlap. Whether the receiver can recover
either packet is a :doc:`separate question <reception>`.

A Coruña — Two instruments and one receiver
--------------------------------------------

A second instrument, EPCO, now competes with E4CO. At **07:53**
after the start, their direct paths to the ship are 856.0 and
583.5 m. At 1,500 m/s the leading edges arrive 182 ms apart.
Both frames last 932 ms. How much time do they share?

.. video:: /showcases/underwater/coruna/doc/coruna-collection.mp4
   :width: 100%
   :playsinline:
   :alt: The vessel hears overlapping acoustic reports, then collects the same measurements with the second transmission delayed.

The overlap is about **750 ms**. At **0:09** of the video, watch
the second sender hold its report for two seconds. It keeps its
original sampling time. Pause at **0:31** and predict which readings
still fail. Look for an obstructed path when the video reveals the
result at **0:52**.

Use :doc:`the two-station comparison
</showcases/underwater/coruna/doc/collection>`. Staggering the
bursts changes six deliveries into twelve out of fourteen. Only when
the simulated wall is removed do all fourteen reach shore. Time
separation cannot open an obstructed path. Keep the two effects
separate when explaining the last two losses.

Chart © Instituto Hidrográfico de la Marina. Noncommercial use only.
Unsuitable for navigation.

Exercises and next step
-----------------------

1. A transmitter 450 m from a receiver sends a 0.4 s frame at 1 s.
   At 1,500 m/s, its arrival runs from 1.3 to 1.7 s. A second sender
   150 m from the receiver starts at 1.4 s for 0.4 s. Its arrival runs
   from 1.5 to 1.9 s. The overlap is 0.2 s.
2. Repeat with the second sender starting at 1.6 s. The arrivals touch
   at 1.7 s but do not overlap in this ideal timing calculation. Power,
   multipath and receiver recovery may impose further constraints.
3. Keep B's start at 100 ms and move the buoy from 240 m back to
   the midpoint. A now arrives first by 100 ms. The diagram shows
   **300 ms of overlap**. You still need a receiver model to decide
   which packet survives.

The :doc:`acoustic channel chapter <channel-models>` explains the
propagation and receiver assumptions. Continue with
:doc:`Chapter 22 <carrier-sensing>` to decide what a sender can learn in time to act.

How can the senders avoid a collision?
--------------------------------------

.. _when-does-a-collision-repeat:

:doc:`Predict when two senders can hear each other <carrier-sensing>`.

.. _how-much-silence-should-a-schedule-leave:
.. _testing-access-rules-in-ardora:

:doc:`Compare reservations, short tones and assigned turns <scheduled-access>`.
