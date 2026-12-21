ARDORA documentation
====================

Model how a ship, a buoy or an underwater vehicle exchanges data with
shore. ARDORA runs on OMNeT++ and the INET Framework.

.. image:: showcases/maritime/sea.svg
   :alt: A vessel shares radio and satellite links while a seabed sensor sends observations through a relay and a gateway buoy.

Start with :doc:`install` to send three datagrams from a sensor to a buoy.
To explore without installing the simulator, change the distance in the
:doc:`interactive physics explorer <tutorials/maritime/doc/explorer>` or
watch :doc:`a shared radio in action <showcases/maritime/radio>`.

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
