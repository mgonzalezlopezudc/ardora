22. Random access and carrier sensing
=====================================

.. image:: ../chapter-art/users-guide/carrier-sensing.webp
   :class: chapter-art
   :width: 100%
   :alt: Sound from a distant transmitter travels toward a listening instrument on a rocky ledge.

A sensor hears silence. Is it safe to send? The answer depends on what
could already be travelling towards it. Carrier sensing observes the
sender's local channel, while success depends on the arrivals at a receiver.

.. _ug:underwater:access:

Propagation delay and channel access
------------------------------------

Recall the :doc:`two sensors separated by 300 m <sharing>`.
A station listening 150 ms after its neighbour starts still hears
silence. The first energy takes 200 ms to reach it. Compare that
blind interval with the duration of a packet before choosing a
medium access control (MAC) protocol.

Carrier sense multiple access (CSMA) can still avoid transmissions
once the other signal arrives. Reserving the channel first trades extra
control traffic for fewer long overlaps. Assigning separate time slots
trades unused capacity when a sender is quiet for predictable access.
A common clock alone cannot assign slots. Two synchronized senders can
still choose the same one.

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

This calculation treats any positive overlap as a failure and ignores
power differences, capture and partial decoding. It is a timing baseline,
not a prediction for every receiver.

That probability describes the random example. Applying it to the
periodic pair would hide the repeated collisions. Before using the
:ref:`access calculator <maritime-explorer-mac>`, decide whether
the senders in your experiment actually choose independent times.

Set five competing sources to 0.08 attempts per second each and
the range to 300 m. The calculator's rate is **per node**, so
the combined rate is 5 × 0.08 = 0.4 attempts per second.
At 2 kbit/s, 100 bytes occupy 400 ms in this calculation. Check the
overlap probability, then double the **bitrate** to 4 kbit/s while
keeping the attempt rate fixed. The burst now lasts 200 ms.
The overlap probability falls from **27.4% to 14.8%**, but sound
still takes **200 ms** to reach the other sensor. A whole burst
can now leave before the other sensor hears its first bit.
The pilot warning at 300 m concerns a different access method
in :doc:`Chapter 23 <scheduled-access>`.

.. raw:: html
   :file: ../instruments/mac.html

A controlled comparison
-----------------------

In ``showcases/acousticnetwork/schedule.ini`` A and B are 300 m apart
with a buoy midway. In the baseline ``Sense`` configuration A has a
report ready at 1 s. Its MAC draws three 100 ms backoff slots and
starts transmitting at 1.300 s. The leading edge reaches B at 1.500 s.
B's report is ready at 1.600 s, so B hears A and starts at 2.480 s.
The buoy receives all four reports. What changes if B is ready at
1.400 s?

Run the following pair from ``showcases/acousticnetwork`` with an
activated release build. Each output directory is independent.

.. code-block:: sh

   results=$(mktemp -d)
   ardora --release -u Cmdenv -f schedule.ini -c Sense -r 0 \
       --cmdenv-express-mode=false --result-dir="$results/base" >"$results/base.log" 2>&1
   ardora --release -u Cmdenv -f schedule.ini -c Sense -r 0 \
       '--*.sensorB.app[0].startTime=1.4s' \
       --cmdenv-express-mode=false --result-dir="$results/early" >"$results/early.log" 2>&1
   grep -B1 'Transmission started:' "$results"/*.log
   grep 'backoff period' "$results/early.log"
   grep -F 'sink.app[0] packetReceived:count ' "$results"/*/*.sca

In the early run B starts at 1.400 s, before A's sound reaches it.
The first two arrivals overlap for 880 ms and two of four reports reach
the buoy. The baseline delivers four.

Why does the second pair survive in the early run? The applications
keep their five-second period, but the MACs draw new backoffs. A starts
at 6.300 s. B has a report ready at 6.400 s and draws three slots.
After just one slot, A's signal reaches B at 6.500 s. B freezes the
countdown until the signal ends at 7.480 s, waits the remaining
200 ms and transmits at **7.680 s**. Only the application schedule
repeats exactly.

The baseline and early runs change only B's report time. Comparing
``Sense`` with ``Immediate`` also changes the frame overhead in this
experiment. ``Sense`` sends a 0.980 s frame while ``Immediate`` sends
0.996 s. These two examples expose a timing mechanism, not a fleet-wide
loss probability. The :doc:`complete comparison
</showcases/underwater/scheduling/doc/index>` includes the four access
schemes and their frame accounting.

Exercises and sources
---------------------

1. For a 400 ms burst and a competing Poisson arrival rate of 0.4 per
   second, the ideal chance of any overlap is about 27%. State why this
   is not necessarily the packet error probability. Capture, partial
   overlap and decoding are omitted.
2. In the comparison above, move B's ready time back to 1.600 s. It can
   hear A at 1.500 s, before it needs access. Check that the first B
   transmission follows the end of A at B, rather than assuming it starts
   when the report becomes ready.
3. If two periodic sources keep the same phase, explain why collisions
   may repeat even at low load. Every pair of arrival intervals shifts by
   the same period.

:doc:`Chapter 21 <sharing>` derives the travel times. The packet-level limitations are
in :doc:`Chapter 5 <reception>`. Continue with :doc:`Chapter 23 <scheduled-access>` to compare
contention with reserved time.
