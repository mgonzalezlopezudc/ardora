ARDORA Maritime Network Simulator
=================================

.. image:: doc/src/chapter-art/ardora-at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed sensor sends a reading by sound to a buoy, which relays it by radio to shore. A research ship communicates with a satellite while an autonomous vehicle surveys the water below.

At 3.384 s a buoy receives a temperature reading from an instrument on the
seabed. The instrument took the measurement at 1 s. That’s a 2.384-second
trip. Sound needs just a tenth of a second to travel the 150 m to the
surface.

Where did the other 2.284 seconds go?

The first two frames to cross the water carry no temperature data at all.
The sensor is finding out where to send the third. You can trace all three
in ARDORA, then follow the reading to shore. In one OMNeT++ simulation you
can see how underwater communication, vessel motion and marine radio each
affect the age of the reading on the operator’s screen.

Follow :doc:`install` to build ARDORA and receive three packets at
a buoy. The :doc:`user guide <doc/src/users-guide/ch-maritime>`
explains the physics and protocols behind the experiments, from the
:doc:`radio horizon <doc/src/users-guide/horizon>` to the
:doc:`water column <doc/src/users-guide/water-column>`. The
:doc:`developer guide <doc/src/developers-guide/ch-maritime>`
follows the events through the code.

Choose a first experiment
-------------------------

* **On the coast**, :doc:`predict the course of a ferry
  <doc/src/users-guide/chart>`. Then follow :doc:`a ship that stops
  reporting for 90 seconds <showcases/ais/vesseltracking/doc/index>`.
  Why does the gap on the chart last longer than the silence?
* **Underwater**, :doc:`move the buoy <doc/src/users-guide/sharing>`
  until the second packet arrives first. Compare :doc:`four ways of
  sharing the channel <showcases/underwater/scheduling/doc/index>` with
  the sensors sending the same readings.
* **At the gateway**, :doc:`find the missing reading in Step 2
  <tutorials/maritime/doc/index>`. Then compare :doc:`two paths to shore
  <doc/src/users-guide/freshness>` that deliver every reading. For how much
  of the watch can the operator see a recent sample?

You can work through the diagrams and the :doc:`interactive calculations
<tutorials/maritime/doc/explorer>` in a browser. For the experiments you
will need ARDORA and the :doc:`INET features for your network <COMPATIBILITY>`.
Use the :doc:`learning map <tutorials/maritime/doc/learning-map>` to
find a term or the :doc:`showcase index <showcases/maritime/index>`
to choose a comparison. The :doc:`researcher’s guide
<doc/src/researchers-guide/index>` shows how to design your own.

.. toctree::
   :caption: Getting started
   :maxdepth: 1

   Installation and first run <install>
   Choosing an INET build <COMPATIBILITY>
   doc/src/users-guide/at-sea
   Tutorial <tutorials/maritime/doc/index>

.. toctree::
   :caption: User guide
   :maxdepth: 2

   doc/src/users-guide/ch-maritime

.. toctree::
   :caption: Experiments and research
   :maxdepth: 1

   Physics explorer <tutorials/maritime/doc/explorer>
   Three labs <tutorials/maritime/doc/labs>
   Autonomous survey <tutorials/maritime/doc/autonomous-survey>
   Learning map and glossary <tutorials/maritime/doc/learning-map>
   Showcases <showcases/maritime/index>
   Researcher’s guide <doc/src/researchers-guide/index>

.. toctree::
   :caption: Development and migration
   :maxdepth: 1

   Developer guide <doc/src/developers-guide/ch-maritime>
   Contributor’s guide <doc/src/contributors-guide/index>
   Migration notes <doc/src/migration-guide/index>

.. toctree::
   :caption: API reference
   :maxdepth: 1

   doc/src/api
