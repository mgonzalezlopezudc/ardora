Migration notes
===============

Start with :doc:`/COMPATIBILITY` if you are moving an existing scenario from
the standalone maritime INET branch to ARDORA, checking optional INET feature
dependencies, or updating build flags.

Find an example from an older checkout
---------------------------------------

Suppose a paper asks you to enable ``AisExamples``. ARDORA builds
the maritime models together. Go to ``examples/ais`` and choose a
configuration there. The table maps the old feature names to the
:doc:`starting configurations <../users-guide/ch-maritime>`. Check
INET's optional dependencies separately before using a 3D scene.

.. list-table::
   :header-rows: 1

   * - Former feature
     - Directory
   * - ``AisExamples``
     - ``examples/ais``
   * - ``VdesExamples``
     - ``examples/vdes``
   * - ``MaritimeOsgVdesShowcase``
     - ``showcases/maritime-osg-vdes``
   * - ``AcousticAnalyticalExamples``
     - ``showcases/acoustic``
   * - ``MaritimeOsgShowcase``
     - ``showcases/maritime-osg-underwater``
   * - ``AcousticNetworkingShowcases``
     - ``showcases/acousticnetwork``
   * - ``JanusExamples``
     - ``examples/janus``
   * - ``RuntimeRoutingShowcase``
     - ``showcases/underwaterranging``
   * - ``DtnCollectionShowcase``
     - ``showcases/dtncollection``
   * - ``AdaptiveObservationShowcase``
     - ``showcases/maritimegatewayvde/adaptive``


Update an existing model
------------------------

The nine notes below document earlier targeted changes to individual ARDORA
models. Use the table to jump directly to the subsystem affected by your
configuration or C++ extension.

.. list-table:: Migration notes grouped by subsystem
   :header-rows: 1
   :widths: 26 42 32

   * - Subsystem
     - What changed
     - Migration note
   * - **AIS & VDES shore stations**
     - Renamed shore base station NED types for consistent naming
     - :doc:`development/ais-shore-station`, :doc:`development/vdes-shore-station`
   * - **AIS, ASM & VDE-TER radio wiring**
     - Tuning, sensing, and data channels now follow explicit MAC/receiver connections
     - :doc:`development/ais-receiver-inputs`, :doc:`development/asm-receiver-inputs`, :doc:`development/vdes-ter-receiver-inputs`
   * - **Fixed acoustic modems**
     - Updated receiver configuration for fixed-duration modem timing
     - :doc:`development/fixed-acoustic-modem-timing`
   * - **Observation gateways & DBR**
     - Updated :ned:`MarineObservationGateway` subclass hooks and DBR gateway selection
     - :doc:`development/maritime-observation-queue`, :doc:`development/maritimedbr-gateway-selection`
   * - **BPv7 bundle security**
     - Updated primary and payload integrity provider configuration
     - :doc:`development/dtn-primary-payload-integrity`

.. toctree::
   :glob:
   :maxdepth: 1

   development/*
