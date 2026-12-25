Connecting the two AIS listening paths
======================================

Which radio should change channel when the station receives a
regional assignment? :ned:`AisMac` follows its receiving connections
for tuning, carrier sensing and radio mode changes. The path depends
on how the station operates.

* **Operational station.** Trace channel A to ``receiveIn[0]``
  and channel B to ``receiveIn[1]``. Each connection must start
  at an :ned:`AisTunableRadio` or a subclass.
* **Scripted station.** Set ``radioPortModule`` to the port whose
  ``receiveOut[0]`` and ``receiveOut[1]`` lead back to the A and B
  radios. This lets a test inject a packet at a MAC input without
  losing the association with the radio.

Use the supplied ports as a wiring example. They already provide
these paths.
