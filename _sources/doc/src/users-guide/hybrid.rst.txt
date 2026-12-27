19. Choosing between acoustic and optical links
===============================================

A higher bit rate does not by itself determine which link delivers
more useful data. Compare the same observations over the same time
interval, including failed contacts, listening and retransmissions.

During one pass a vehicle moves out of the optical beam and
back in. The instrument sends three 16-byte readings. The middle
one falls between the two alignment windows. In the :doc:`survey comparison
</showcases/underwateroptical/doc/index>`, ``OpticalBearer`` delivers
32 bytes and ``AcousticBearer`` delivers 48 bytes over the eight-second
survey. These are outcomes for the configured track and offered traffic,
not universal throughput rankings. Inspect the contact windows and
packet identities as well as the byte counts.

Suppose a sensor spends 6 J over that interval and delivers three unique
readings. Its cost is 2 J per delivered reading. If it delivers only two
while using the same energy, the cost is 3 J per reading. Use the same
observation interval and include idle power for both links. Do not count
retransmitted copies as new readings.

The :doc:`acoustic energy example <ch-acoustic>` accounts for the time
spent transmitting and listening. Splitting one report into two adds
0.5436 J in that setup because each packet has its own framing. A
comparison with an optical link must account for both radios' electrical
power and for the readings actually delivered.

.. figure:: maritime/acoustic-framing-cost.svg
   :width: 100%
   :align: center
   :alt: Stacked bars comparing OneReport (1.180 s airtime, 1.5620 J) against TwoReports (1.784 s airtime, 2.1056 J) showing the duplicated 0.100 s preamble and 63 bytes of headers.

   Compare the purple and orange sections with the green payload.
   Splitting the report doubles the fixed cost. It might still help
   if a link drops long frames more often. These runs deliver both
   halves, so they measure only the cost of the extra framing.


Check your decision
-------------------

Run ``OpticalBearer`` and ``AcousticBearer`` in
``showcases/underwateroptical``. Compare delivered sample identities,
contact times and bytes. Those observations do not establish joules per
reading unless energy consumption is also recorded for both runs. Before
claiming a deployment advantage, test alignment, water clarity and the
cost of waiting for a vehicle. Next, inspect the provenance of channel
inputs in :doc:`channel-models`.
