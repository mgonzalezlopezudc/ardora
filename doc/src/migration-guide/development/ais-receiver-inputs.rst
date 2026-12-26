Connecting the two AIS listening paths
======================================

.. image:: ../../chapter-art/photorealistic/two-listening-paths.svg
   :alt: The station follows channel A through input 0 and channel B through input 1 to find the two listening radios.

In the Automatic Identification System (AIS) a ship can listen on two
channels. A coast station can tell the ship to change channels in a particular
area. Which radio should the medium access controller tune? :ned:`AisMac`
follows the receiving connections for tuning, carrier sensing and radio mode
changes. The path depends on how the station operates.

* **Operational station.** Trace channel A to ``receiveIn[0]``
  and channel B to ``receiveIn[1]``. Each connection must start
  at an :ned:`AisTunableRadio` or a subclass.
* **Scripted station.** Set ``radioPortModule`` to the port whose
  ``receiveOut[0]`` and ``receiveOut[1]`` lead back to the A and B
  radios. This lets a test inject a packet at a MAC input without
  losing the association with the radio.

Use the supplied ports as a wiring example. They already provide
these paths.
