ARDORA documentation
====================

A ship broadcasts its position. A sensor sends a reading to a buoy.
What reaches shore, and how old is the information when it arrives?
Use ARDORA with OMNeT++ and the INET Framework to follow either journey.

.. image:: showcases/maritime/sea.svg
   :alt: A vessel shares radio and satellite links while a seabed sensor sends observations through a relay and a gateway buoy.

**Try it in your browser.** Move the receiver farther away in the
:doc:`physics explorer <tutorials/maritime/doc/explorer>` and see how
much signal power it loses. Or watch a ship
:doc:`share one radio <showcases/maritime/radio>` between services.

**Run your first simulation.** Follow :doc:`install` to send three
datagrams from a sensor to a buoy. Then use the
:doc:`tutorial <tutorials/maritime/doc/index>` to carry the readings
on to shore and find out which ones arrive in time.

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
