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

Parts I–VII lead to :doc:`the monitoring mission
<doc/src/users-guide/monitoring-mission>`. For each experiment, write
down what you expect, which node could observe it and what you
actually measured. In Part VIII, use that record to :doc:`explain
a gap in a harbour track <doc/src/systems/50>` and design an observatory. Part IX takes you
:doc:`inside ARDORA <doc/src/development/60>` to implement and test
a new access rule.

Choose a course
~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 31 27 42

   * - Your question
     - Parts to read
     - Where to take measurements
   * - What can a ship learn from shore?
     - I → II → VI → VII
     - :doc:`A Coruña arrival <showcases/vdes/coruna/doc/index>`
   * - How should instruments share the water?
     - I → III → IV → VI → VII
     - :doc:`Two stations, one ship <showcases/underwater/coruna/doc/collection>`
   * - Can a vehicle reach its target?
     - I → III → IV → V → VII → VIII
     - :doc:`Autonomous survey <tutorials/maritime/doc/autonomous-survey>`
   * - Will the system still work after a failure?
     - I–VIII
     - :doc:`Design review <doc/src/systems/59>`
   * - How do I add a protocol?
     - IV → VII → IX
     - :doc:`The access exercise <doc/src/development/64>`

The :doc:`course map <doc/src/course>` gives starting points,
experiments and a way to check each decision. For the complete book,
start with Chapter 1 and follow the numbered chapters through 70.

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
   :caption: Part VIII — Maritime systems in operation
   :maxdepth: 1

   doc/src/systems/50
   doc/src/systems/51
   doc/src/systems/52
   doc/src/systems/53
   doc/src/systems/54
   doc/src/systems/55
   doc/src/systems/56
   doc/src/systems/57
   doc/src/systems/58
   doc/src/systems/59

.. toctree::
   :caption: Part IX — Developing new maritime communication models
   :maxdepth: 1

   doc/src/development/60
   doc/src/development/61
   doc/src/development/62
   doc/src/development/63
   doc/src/development/64
   doc/src/development/65
   doc/src/development/66
   doc/src/development/67
   doc/src/development/68
   doc/src/development/69
   doc/src/development/70

.. toctree::
   :caption: Appendices
   :maxdepth: 1

   doc/src/appendices/a
   doc/src/appendices/b
   doc/src/appendices/c
   doc/src/appendices/d
   doc/src/appendices/e
   doc/src/appendices/f
   doc/src/appendices/g
   doc/src/appendices/h
   doc/src/appendices/i
   doc/src/appendices/j

.. toctree::
   :caption: Practical work
   :maxdepth: 1

   Course map <doc/src/course>
   Experiment finder <doc/src/experiments>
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
