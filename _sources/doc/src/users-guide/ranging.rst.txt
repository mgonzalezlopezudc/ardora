30. Acoustic ranging
====================

.. image:: ../chapter-art/users-guide/ranging.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey vehicle and an anchored acoustic transponder exchange pulses across a sandy channel.

The first bit of a reply reaches a vehicle 240 ms after it finishes
sending a request. The responder waited
40 ms. How far away is it? At a constant sound speed of 1,500 m/s and
with negligible movement, sound spent 200 ms on the two legs and the
range is **150 m**. Counting the responder's wait as travel would give
180 m.

.. _ug:underwater:ranging:

Position from sequential range measurements
-------------------------------------------

In **two-way ranging** a vehicle sends a request to an anchor at a
known position and estimates distance from the round-trip interval.
It subtracts the anchor's processing wait before converting time to
distance. The example assumes accurate clock rates, equal outward and
return travel times, and negligible movement during the exchange.
The clocks need not have the same offset.

Why send a reply? Measuring one-way delay would require comparing
a departure time on one clock with an arrival time on another. An
unknown offset of 10 ms could look like 15 m of extra water. In a
round trip the vehicle measures an interval on its own clock and
the anchor measures its wait on its own clock. Each clock's fixed
offset cancels in the subtraction. A clock that runs fast will still
overstate the duration of its interval.


.. figure:: maritime/sequential-ranging-trilateration.svg
   :width: 100%
   :alt: Request and reply timing and ranges to four anchors.

   The timing ladder on the left subtracts the responder's wait. The
   geometry on the right is examined in :doc:`localization`.

With round-trip interval :math:`T`, responder wait :math:`w`, and sound
speed :math:`c`, the stationary equal-leg approximation is
:math:`r=c(T-w)/2`. In this model, :math:`T` runs from the end of
request transmission to the start of reply reception. The wait runs from
the end of request reception to the start of reply transmission. These
boundaries exclude request and reply airtime from the travel-time estimate.
A 10 ms error in the subtracted wait changes this range by 7.5 m at
1,500 m/s. The factor of two matters here. An extra 10 ms in the
round trip changes the inferred one-way travel time by 5 ms.

The exchange measures an interval, not an instantaneous photograph.
If the vehicle moves during the two legs, the outward and return
distances need not match. The midpoint timestamp is an approximation
whose error depends on the motion and geometry. Sequential replies also
refer to different instants. :doc:`fusion` shows how the model aligns
those constraints and what information it uses to do so.

Follow a real exchange in the :doc:`ranging showcase
</showcases/underwaterranging/doc/index>`. The live endpoint polls anchors
one at a time, and a timeout consumes time even though it produces no
range. Compare ``DbrLive`` with its replay control. In run 0 a request
times out at 5.743 s and the fix is unavailable until 8.215 s. Check
request, reply, timeout and publication times before counting a fix.

Exercises
---------

1. With 300 ms round trip, 100 ms wait and 1,500 m/s sound speed, the
   same stationary calculation gives **150 m**.
2. Recalculate the opening example at 1,480 m/s. The result is **148 m**.
   This shows sound-speed sensitivity, not a complete uncertainty budget.
3. Poll four anchors with a 10 ms inter-anchor gap. The cycle takes more
   than 30 ms because each exchange or timeout also consumes time.

The :doc:`showcase </showcases/underwaterranging/doc/index>` documents
the synthetic ranging setup, outcomes and its limits.
