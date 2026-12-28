19. Choosing between acoustic and optical links
===============================================

.. image:: ../chapter-art/users-guide/hybrid.webp
   :class: chapter-art
   :width: 100%
   :alt: A vehicle moves above the optical beam from a seabed instrument while a sound pulse spreads toward it.

A higher bit rate does not by itself determine which link delivers
more useful data. Compare the same observations over the same time
interval, including failed contacts, listening and retransmissions.

A survey vehicle carries the transmitter. A fixed logger receives
its readings. The vehicle moves sideways without turning, carrying
the beam with it. It sends a 16-byte reading at 1, 4 and 7 s. Which
readings would you expect to reach the logger on each link?

Use the :doc:`beam geometry <optical>`. At 1 and 7 s the logger sits
on the beam axis, 10 m ahead. At 4 s the vehicle has shifted 10 m
sideways. The line to the logger now makes a 45° angle with the
beam axis. That exceeds both the transmitter's 20° half-angle and
the receiver's 20° field-of-view half-angle. Steering the transmitter
alone would still leave the receiver looking the wrong way.

.. figure:: maritime/survey-delivery.svg
   :width: 100%
   :alt: The optical link delivers the readings sent at 1 and 7 s. The acoustic link also delivers the reading sent at 4 s.

   The columns give send times. Read down the 4 s column to find
   the single observation that accounts for the difference.

Over all eight seconds of the :doc:`survey comparison
</showcases/underwateroptical/doc/index>`, ``OpticalBearer`` delivers
32 bytes, or 4 B/s. ``AcousticBearer`` delivers 48 bytes, or 6 B/s.
Each run sends every reading through one interface. A missed optical
reading stays lost. To study a transmitter that can choose a link for
each reading, see the :doc:`Step 3 selector <at-sea>`.

These rates depend on the track and the sampling times. If the
vehicle had stayed silent at 4 s, the two runs would have offered
only the readings that both links delivered.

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

To compare energy per reading in this survey, divide the optical
energy by two and the acoustic energy by three. The optical link
would have to use less than two thirds of the acoustic energy to
win on that measure.

Check your decision
-------------------

Run ``OpticalBearer`` and ``AcousticBearer`` in
``showcases/underwateroptical``. Compare delivered sample identities,
contact times and bytes. Those observations do not establish joules per
reading unless energy consumption is also recorded for both runs. Before
claiming a deployment advantage, test alignment, water clarity and the
cost of waiting for a vehicle. Next, inspect the provenance of channel
inputs in :doc:`Chapter 20 <channel-models>`.
