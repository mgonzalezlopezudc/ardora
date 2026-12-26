ARDORA Maritime Network Simulator
=================================

.. image:: doc/src/chapter-art/ardora-at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed sensor sends a reading by sound to a buoy, which relays it by radio to shore. A research ship communicates with a satellite while an autonomous vehicle surveys the water below.

An instrument on the seabed takes a temperature reading at 1 s. Sound carries
it to a buoy, a floating station at the surface. The buoy has the reading by
3.384 s. How long before someone ashore can use it?

ARDORA brings underwater communication, vessel motion and marine radio into
one OMNeT++ simulation. Follow one reading from the instrument to the
operator. You can measure both the time spent sending it and the time spent
waiting for a ship or satellite to come within reach.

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
  <doc/src/users-guide/freshness>` that deliver every reading. How much
  of the watch does the display show a recent sample?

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
