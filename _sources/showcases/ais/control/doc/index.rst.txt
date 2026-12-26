Which shore command changes the reporting rate?
===============================================

The ship sends 42 position reports in eight minutes. Shore issues two
commands and the count rises to 69. Take one command away and you can still
get 69. Take the other away instead and you’re back at 42.

Which command bought those 27 extra reports?

In the Automatic Identification System (AIS) a station’s **class** determines
the rules it uses to report. Follow ship 0, the Class A station. Run each
command separately and then together.

:ned:`AisShoreStation` sends the commands over the air. When the ship decodes
one, its medium access controller, :ned:`AisMac`, can change the schedule or
the radio settings. Count transmissions **aboard ship 0**. At shore a missing
report could mean either that the vessel skipped a transmission or that the
receiver missed it.

.. figure:: control.svg
   :width: 100%
   :alt: Ship 0 transmits 42 times with neither command or Message 22 alone, and 69 times whenever Message 16 is present.

   Run 0, seed set 1, 480 s, measured at the ship MAC. Separating the two
   commands into single-intervention controls reveals an effect that is hidden
   in the combined run.

.. video:: control-packets.mp4
   :width: 100%
   :align: center

``ShoreControl``, run 0. Compare ship 0’s reporting intervals after Message
16 and after Message 22. The animation selects bursts around each command.

Two ways to influence a fleet
-----------------------------

Under normal autonomous operation, an AIS transceiver selects its own
reporting interval according to its vessel class, speed, and course changes.
Shore authorities can override that behavior in two complementary ways:

* **Assigned mode (Message 16)** uses the Maritime Mobile Service Identity
  (MMSI), a station identifier, to select which ships must respond. It
  instructs them to adopt a prescribed reporting rate or slot offset, directly
  altering how many slots they demand per minute.
* **Channel management (Message 22)** defines geographic regions and assigns
  operating frequencies or transmit power within them, which can redirect where
  receivers must listen even when total transmission counts remain unchanged.

Open ``examples/ais/omnetpp.ini`` to inspect the harbor geometry. Three ships
sit 1,200 m north of the origin at different east-west offsets: ship 0 is a
Class A vessel, ship 1 is Class B self-organizing (SO), and ship 2 is Class B
carrier-sense (CS).

.. literalinclude:: ../../../../examples/ais/omnetpp.ini
   :language: ini
   :lines: 28-36

The ``ShoreControl`` configuration adds two commands on channel A: a
Message 16 position-rate assignment scheduled at 86 s, followed by a regional
Message 22 at 130 s. The hexadecimal strings in the INI file specify the contents of the AIS
messages. The base station still has to transmit each burst. Each vessel's MAC
can act on a command only after its receiver decodes it.

Separate the two interventions
------------------------------

From ``examples/ais``, run the uncommanded baseline (``MixedFleet``), the
combined ``ShoreControl`` scenario, and two single-command variants extracted
directly from the same configuration. Writing each run into its own
subdirectory prevents the three ``ShoreControl`` executions from overwriting
one another's scalar files.

.. code-block:: sh

   out=$(mktemp -d)
   ardora --release -u Cmdenv -c MixedFleet -r 0 --result-dir="$out/base"
   ardora --release -u Cmdenv -c ShoreControl -r 0 --result-dir="$out/both"
   for t in 86 130; do
       command=$(grep 'shoreCommands' omnetpp.ini | grep -o "<command time='${t}s'[^>]*/>")
       ardora --release -u Cmdenv -c ShoreControl -r 0 --result-dir="$out/$t" \
           "--*.shore.mac.shoreCommands=xml(\"<commands>$command</commands>\")"
   done
   grep 'reportsTransmitted:count' "$out"/*/*.sca

Interpret the four counts
-------------------------

At the shore base station, ``reportsTransmitted:count`` rises cleanly with the
number of injected commands: 77 without commands, 78 with either single
command, and 79 with both. Message 16 at 86 s adds 27 reports for ship 0. With
Message 22 alone the count stays at 42. Ships 1 and 2 each transmit five times
under all four conditions.

Those totals isolate the reporting-rate effect in this geometry, but they do
not by themselves prove whether a vessel adopted the regional Message 22
settings. To verify regional channel management, inspect the carrier frequency
of each transmitted burst alongside the vessel's coordinates relative to the
configured region. And to see what happens when extra transmissions collide
with dense traffic, compare these counts with
:doc:`../../trafficdensity/doc/index`: in a crowded harbor, would a shore
receiver actually decode all 27 additional reports?
