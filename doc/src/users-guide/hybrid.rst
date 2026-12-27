19. Choosing between acoustic and optical links
===============================================

A higher bit rate does not by itself determine which link delivers
more useful data. Compare the same observations over the same time
interval, including failed contacts, listening and retransmissions.

A vehicle visits an instrument three times. The optical beam can carry
more data during alignment, while sound may remain usable when the beam
misses. In the :doc:`survey comparison
</showcases/underwateroptical/doc/index>`, ``OpticalBearer`` delivers
32 bytes and ``AcousticBearer`` delivers 48 bytes over the eight-second
survey. These are outcomes for the configured track and offered traffic,
not universal throughput rankings. Inspect the contact windows and
packet identities as well as the byte counts.

Suppose a sensor spends 6 J over that interval and delivers three unique
readings. Its cost is 2 J per delivered reading. If it delivers only two
while using the same energy, the cost is 3 J per reading. Use the same
observation interval and include idle power for both links. Do not count
retransmitted copies as new readings. The following acoustic energy
experiment shows how to calculate the energy spent.

Measuring the cost of the second preamble
-----------------------------------------

Run ``Listening``, ``OneReport`` and ``TwoReports`` in
``showcases/acousticenergy``. The sensor draws 0.1 W while listening
and 1.0 W while transmitting. Each second of transmission replaces
one second of listening, adding 0.9 J to the listening baseline.

1. In ``Listening``, the sensor uses 5 × 0.1 = **0.5000 J**.
2. In ``OneReport``, it uses 0.5000 + 1.180 × 0.9 = **1.5620 J**.
3. In ``TwoReports``, it uses 0.5000 + 1.784 × 0.9 = **2.1056 J**.
   Splitting the report costs the sensor **0.5436 J** in this setup.

.. figure:: maritime/acoustic-framing-cost.svg
   :width: 100%
   :align: center
   :alt: Stacked bars comparing OneReport (1.180 s airtime, 1.5620 J) against TwoReports (1.784 s airtime, 2.1056 J) showing the duplicated 0.100 s preamble and 63 bytes of headers.

   Compare the purple and orange sections with the green payload.
   Splitting the report doubles the fixed cost. It might still help
   if a link drops long frames more often. These runs deliver both
   halves, so they measure only the cost of the extra framing.

Check ``powerConsumption:timeavg`` on ``sensor.energyStorage``. Multiply
the mean power by the 5 s run length. For example, ``OneReport``
records 0.3124 W, giving 1.5620 J. The last recorded battery sample
can precede the end of the run and miss part of the final listening
interval.

For a modem that also receives data, include each state it visits.
For three states the calculation is
:math:`E = P_{\text{tx}} T_{\text{tx}} + P_{\text{rx}} T_{\text{rx}} + P_{\text{idle}} T_{\text{idle}}`.
Use the electrical power drawn by the modem. The acoustic power
emitted into the water describes the signal reaching other nodes.


Check your decision
-------------------

Run ``OpticalBearer`` and ``AcousticBearer`` in
``showcases/underwateroptical``. Compare delivered sample identities,
contact times and bytes. Those observations do not establish joules per
reading unless energy consumption is also recorded for both runs. Before
claiming a deployment advantage, test alignment, water clarity and the
cost of waiting for a vehicle. Next, inspect the provenance of channel
inputs in :doc:`channel-models`.
