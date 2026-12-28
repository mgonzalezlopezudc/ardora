30. Acoustic ranging
====================

.. image:: ../chapter-art/users-guide/ranging.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey vehicle and an anchored acoustic transponder exchange pulses across a sandy channel.

The first bit of a reply reaches a vehicle 240 ms after it finishes
sending a request. The responder waited 40 ms. How far away is it?
At a constant sound speed of 1,500 m/s and
with negligible movement, sound spent 200 ms on the two legs and the
range is **150 m**. Counting the responder's wait as travel would give
180 m.

.. _ug:underwater:ranging:

From round-trip time to distance
---------------------------------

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
   :alt: A 100 ms outward journey, 40 ms wait and 100 ms return give a 240 ms round trip. A second panel shows a vehicle and its reflection across a plane of three anchors.

   Read the left panel from top to bottom. Only the sloping arrows
   represent travel through water. Repeat the exchange with each
   anchor on the right to obtain the ranges used in :doc:`the next chapter <localization>`.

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
refer to different instants. :doc:`Chapter 32 <fusion>` shows how the model aligns
those constraints and what information it uses to do so.

How long does a range take to obtain?
--------------------------------------

Follow the first simulated exchange in ``DbrLive``, run 0 of the
:doc:`ranging showcase </showcases/underwaterranging/doc/index>`.
The relay and anchor 0 differ by 1 m along each axis. The range is
:math:`\sqrt{3}` m, so each leg takes about 1.155 ms. The anchor
waits 60 ms. The round-trip interval used for ranging is therefore
about **62.31 ms**.

Now count the time for which this exchange occupies the initiator.
Each 34-byte frame takes 272 ms at 1,000 bit/s. The request starts
at 0.100 s and ends at 0.372 s. The first reply bit arrives at
0.43431 s, but the relay can use the reply only at **0.70631 s**.
The exchange takes 606.31 ms in all. After a 10 ms gap the relay
starts the next request.

An unanswered request also consumes time. In ``DbrLive`` the first
anchor shuts down at 3.472 s. A request times out at 5.743 s and
the relay loses its **fix**, the position estimated from the ranges.
The anchor restarts at 6.472 s, but the relay must poll it again.
Only at 8.215 s does the relay regain a fix. The replay control
``DbrReplayBias`` supplies a depth throughout, bypassing this wait.

Exercises
---------

1. Return to the opening 240 ms round trip with a 40 ms wait. A
   second anchor replies after a 100 ms wait and its round trip
   takes 300 ms. At 1,500 m/s, which anchor is farther away?
2. Keep the opening times and change the assumed speed to 1,480 m/s.
   How much does the range estimate change?
3. Suppose all four exchanges take 606.31 ms each, with 10 ms between
   them. How long from the start of the first request to the end of
   the last reply?

**Check your reasoning.** Both anchors are **150 m** away. The longer
wait accounts for the entire increase in round-trip time. At 1,480 m/s
the original estimate falls to **148 m**. The four exchanges take
4 × 606.31 + 3 × 10 = **2,455.24 ms**. There are only three gaps
before the last reply. In a real poll the four ranges can differ.

The :doc:`showcase </showcases/underwaterranging/doc/index>` documents
the synthetic ranging setup, outcomes and its limits.
