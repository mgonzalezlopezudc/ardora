Maritime and Underwater Communications
======================================

*Principles, protocols and simulation with ARDORA*

.. image:: doc/src/chapter-art/ardora-at-sea.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed sensor sends a reading by sound to a buoy, which relays it by radio to shore. A research ship communicates with a satellite while an autonomous vehicle surveys the water below.

A ferry turns while its old course remains on a chart. An underwater
vehicle takes a sample outside its target area. A buoy receives every
temperature reading while a laboratory misses one. What could each
receiver have known when it had to act?

Begin with :doc:`a network at sea <doc/src/users-guide/network-at-sea>`.
By the end of Part I you will be able to draw the path of a reading,
choose how to carry it across the water and predict its arrival time.
Then you will test that prediction in ARDORA, a maritime network
simulator built on OMNeT++ and INET.

How to read this book
---------------------

The book assumes familiarity with digital communications, networking,
OMNeT++ and INET. It introduces navigation, marine radio and underwater
communication from the beginning. You can work through the calculations
on paper. For the experiments, check the :doc:`build options <COMPATIBILITY>`
and :doc:`install ARDORA <install>`.

For the complete course, follow the seven parts in order. Each part
ends with a practical question. Keep your predictions and measurements
for the :doc:`final observatory design <doc/src/users-guide/monitoring-mission>`.

For a shorter route after Part I, follow the :doc:`radio path <doc/src/users-guide/reception>`
to a ship's position report or go straight to :doc:`sound in the water
column <doc/src/users-guide/water-column>`. Both paths lead to the
:doc:`gateway <doc/src/users-guide/ch-observations>`, where we decide
which readings can still reach shore in time.

In the :doc:`tutorial <tutorials/maritime/doc/index>` you build the path
in stages and diagnose a missing reading. Use the :doc:`learning map
<tutorials/maritime/doc/learning-map>` to look up a term, the
:doc:`showcases <showcases/maritime/index>` to choose another comparison
and the :doc:`researcher’s guide <doc/src/researchers-guide/index>` to
design your own.

.. toctree::
   :caption: Part I — The maritime environment
   :maxdepth: 1

   doc/src/users-guide/network-at-sea
   doc/src/users-guide/chart
   doc/src/users-guide/at-sea
   doc/src/users-guide/ch-maritime

.. toctree::
   :caption: Part II — Radio communications at sea
   :maxdepth: 1

   doc/src/users-guide/reception
   doc/src/users-guide/horizon
   doc/src/users-guide/radio-services
   doc/src/users-guide/ch-ais
   doc/src/users-guide/ais-access
   doc/src/users-guide/ch-vdes
   doc/src/users-guide/satellite
   doc/src/users-guide/maritime-services

.. toctree::
   :caption: Part III — The underwater communication channel
   :maxdepth: 1

   doc/src/users-guide/water-column
   doc/src/users-guide/acoustic-loss
   doc/src/users-guide/multipath
   doc/src/users-guide/ocean-noise
   doc/src/users-guide/ch-acoustic
   doc/src/users-guide/optical
   doc/src/users-guide/hybrid
   doc/src/users-guide/channel-models

.. toctree::
   :caption: Part IV — Underwater networking
   :maxdepth: 1

   doc/src/users-guide/sharing
   doc/src/users-guide/carrier-sensing
   doc/src/users-guide/scheduled-access
   doc/src/users-guide/ch-janus
   doc/src/users-guide/architectures
   doc/src/users-guide/relay-timing
   doc/src/users-guide/geographic-routing
   doc/src/users-guide/reliability

.. toctree::
   :caption: Part V — Localization, mobility and autonomous vehicles
   :maxdepth: 1

   doc/src/users-guide/ch-underwater
   doc/src/users-guide/ranging
   doc/src/users-guide/localization
   doc/src/users-guide/fusion
   doc/src/users-guide/vehicle-motion
   doc/src/users-guide/survey
   doc/src/users-guide/cooperation
   doc/src/users-guide/docking

.. toctree::
   :caption: Part VI — Connecting the underwater and surface networks
   :maxdepth: 1

   doc/src/users-guide/ch-observations
   doc/src/users-guide/representation
   doc/src/users-guide/contacts
   doc/src/users-guide/ch-bundles
   doc/src/users-guide/scheduling
   doc/src/users-guide/selection
   doc/src/users-guide/freshness
   doc/src/users-guide/confirmation

.. toctree::
   :caption: Part VII — Designing and evaluating maritime networks
   :maxdepth: 1

   doc/src/users-guide/fidelity
   doc/src/users-guide/controlled-experiments
   doc/src/users-guide/measured-links
   doc/src/users-guide/uncertainty
   doc/src/users-guide/monitoring-mission

.. toctree::
   :caption: Practical work
   :maxdepth: 1

   Choosing an INET build <COMPATIBILITY>
   Installation and first run <install>
   Tutorial <tutorials/maritime/doc/index>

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
