30. Acoustic ranging
====================

A reply arrives 240 ms after the end of a request. The responder waited
40 ms. How far away is it? At a constant sound speed of 1,500 m/s and
with negligible movement, sound spent 200 ms on the two legs and the
range is **150 m**. Counting the responder's wait as travel would give
180 m.

.. _ug:underwater:ranging:

Position from sequential range measurements
-------------------------------------------

A vehicle sends a request to an anchor at a known position. Suppose
the interval from the end of the request to the start of the returning
reply is 240 ms. The anchor waited 40 ms before replying. With matching
clocks, that leaves 200 ms for the sound to travel both ways. At
1,500 m/s, the estimated range is **150 m**. Including the wait would
give 180 m.

In **two-way ranging** the vehicle estimates distance from a
round-trip time after removing the responder's processing wait. The
example assumes the outward and return travel times are equal, and that
movement during the exchange is negligible.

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
:math:`r=c(T-w)/2`. All times must refer to the stated packet boundaries.
A 10 ms error in the subtracted wait changes this range by 7.5 m at
1,500 m/s. A fixed clock offset cancels within each clock's measured
interval, but clock rate error does not. One-way ranging instead needs
a departure time and arrival time in comparable clocks. A 10 ms offset
then corresponds to 15 m of apparent one-way travel.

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
