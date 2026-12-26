Connecting the two AIS listening paths
======================================

.. image:: ../../chapter-art/photorealistic/two-listening-paths.svg
   :alt: The station follows channel A through input 0 and channel B through input 1 to find the two listening radios.

A coast station tells a ship to change channels as it enters an area. The
ship has two Automatic Identification System (AIS) receivers. Which one
will the medium access controller tune?

Follow the wires. :ned:`AisMac` uses the receiving connections for tuning,
carrier sensing and radio mode changes. The path depends on the kind of
station you built.

* **Operational station.** Trace channel A to ``receiveIn[0]``
  and channel B to ``receiveIn[1]``. Each connection must start
  at an :ned:`AisTunableRadio` or a subclass.
* **Scripted station.** Set ``radioPortModule`` to the port whose
  ``receiveOut[0]`` and ``receiveOut[1]`` lead back to the A and B
  radios. This lets a test inject a packet at a MAC input without
  losing the association with the radio.

Use the supplied ports as a wiring example. They already provide
these paths.
