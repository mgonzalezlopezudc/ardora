Migration notes
===============

.. image:: ../chapter-art/photorealistic/a-new-home-for-the-same-station.svg
   :alt: The same shore instance now uses an ARDORA station type and the shared services from INET.

You open a harbour network from the old maritime branch. It imports
``inet.node.ais.AisBaseStation`` and asks you to enable ``AisExamples``. A
global search and replace looks tempting until you reach the first host
that still belongs to INET.

Migrate one station first. Check the type, then its wiring. If you wrote a
custom radio port, gateway subclass or bundle provider, check the
corresponding migration note before rebuilding.

How the projects fit together
------------------------------

The station type describes what the module does. The instance name identifies
this particular station. Change the maritime import to
``ardora.node.ais.AisShoreStation``. Keep ``shore`` as the instance name so
settings such as ``*.shore.enableTracker`` still apply. Shared types such as
``inet.node.inet.StandardHost`` still come from INET.

Check :doc:`/COMPATIBILITY` before compiling. The C++ registrations
still use the ``inet`` namespace. Load one copy of the maritime
classes and select optional framework features in upstream INET.

Find an example from an older checkout
---------------------------------------

ARDORA builds the maritime models together. For ``AisExamples``
open ``examples/ais`` and start with ``MixedFleet``. For the other
former features, use the directories below and the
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

For a network built from the supplied nodes, start with the type
names. If your model assembles its own radios, trace the input paths
as well. The last rows concern extensions that select a gateway or
supply C++ behaviour.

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
