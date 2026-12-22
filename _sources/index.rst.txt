ARDORA documentation
====================

A ship broadcasts its position. A seabed sensor sends a temperature reading to
a surface buoy. What reaches shore, how much energy did the trip cost, and how
old is the reading when an operator finally sees it?

Maritime networks break assumptions that terrestrial simulators take for
granted: underwater sound travels at 1,500 m/s instead of the speed of light,
ocean links vanish between satellite or vessel contacts, and one shipboard VHF
front end must arbitrate safety reports against data uploads. ARDORA models
these coupled physical, protocol, and mission effects with OMNeT++ and the INET
Framework.

.. image:: showcases/maritime/sea.svg
   :alt: A vessel shares radio and satellite links while a seabed sensor sends observations through a relay and a gateway buoy.

Start where your question begins
--------------------------------

.. list-table::
   :header-rows: 1
   :widths: 26 42 32

   * - If you want to…
     - Start here
     - What you will learn
   * - **Explore physics in your browser**
     - :doc:`Interactive physics explorer <tutorials/maritime/doc/explorer>`
     - How range, turbidity, sound speed, and LEO passes shape link margins
   * - **Build your first simulation**
     - :doc:`Install ARDORA <install>` → :doc:`Seabed-to-shore tutorial <tutorials/maritime/doc/index>`
     - Send three seabed readings across acoustic, optical, and DTN links
   * - **Understand a protocol or layer**
     - :doc:`User guide <doc/src/users-guide/ch-maritime>`
     - Worked traces for AIS, VDES, acoustics, optics, JANUS, routing, and BPv7
   * - **Watch worked comparisons**
     - :doc:`Showcases <showcases/maritime/index>` (or :doc:`shared radio <showcases/maritime/radio>`)
     - Controlled pairs with 2D packet animations and 3D OpenSceneGraph views
   * - **Run a publishable study**
     - :doc:`Researcher’s guide <doc/src/researchers-guide/index>`
     - Paired seed design, receiver qualification, and evidence reporting
   * - **Extend models in C++ / NED**
     - :doc:`Developer guide <doc/src/developers-guide/ch-maritime>` & :doc:`Contributor’s guide <doc/src/contributors-guide/index>`
     - Module ownership, signal boundaries, and test derivation from specs

.. toctree::
   :caption: Get started
   :maxdepth: 1

   install
   Tutorial <tutorials/maritime/doc/index>
   User guide <doc/src/users-guide/ch-maritime>
   Researcher’s guide <doc/src/researchers-guide/index>
   Showcases <showcases/maritime/index>

.. toctree::
   :caption: Develop and migrate
   :maxdepth: 1

   Developer guide <doc/src/developers-guide/ch-maritime>
   Contributor’s guide <doc/src/contributors-guide/index>
   COMPATIBILITY
   Migration notes <doc/src/migration-guide/index>

.. toctree::
   :caption: API reference
   :maxdepth: 1

   doc/src/api
