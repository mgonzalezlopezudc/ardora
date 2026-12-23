ARDORA documentation
====================

How old is a temperature reading when it reaches shore? The sound from
the seabed can reach a buoy in milliseconds, yet the reading may wait
hours for a ship to collect it. Meanwhile a coast station can lose track
of that same ship even as it continues to broadcast.

ARDORA is a maritime network simulator built on OMNeT++ and INET.
Use it to follow a signal through the water, a report through a shared
radio channel and a measurement through a network that sometimes has
no path to shore.

.. image:: showcases/maritime/sea.svg
   :alt: A vessel shares radio and satellite links while a seabed sensor sends observations through a relay and a gateway buoy.

Reading this book
-----------------

1. **Start at the waterline.** :doc:`doc/src/users-guide/at-sea` introduces the physics,
   the vessels and the first delay calculation. You can read it without
   installing anything.
2. **Check your prediction.** :doc:`Install ARDORA <install>` and follow the
   :doc:`tutorial <tutorials/maritime/doc/index>`. Find out why a buoy that
   receives three readings might forward only two.
3. **Follow the packet.** The :doc:`user guide <doc/src/users-guide/ch-maritime>`
   compares reception above and below the surface, then explores ships, sound,
   light and moving relays, then brings the readings back to land.
4. **Test an explanation.** Choose a :doc:`showcase <showcases/maritime/index>`
   and use the :doc:`researcher’s guide <doc/src/researchers-guide/index>`
   to decide how much confidence to place in the result.
5. **Change a model.** The :doc:`developer guide <doc/src/developers-guide/ch-maritime>`
   traces events into the code. The :doc:`contributor’s guide <doc/src/contributors-guide/index>`
   shows how to test the change.

Keep these pages handy
-----------------------

* Use the :doc:`interactive explorer <tutorials/maritime/doc/explorer>`
  to vary one physical quantity before running a simulation.
* Look up a term or choose a model in the
  :doc:`glossary and model tables <tutorials/maritime/doc/learning-map>`.
* Test your understanding in the :doc:`three labs <tutorials/maritime/doc/labs>`
  or bring the links together in the
  :doc:`two-source capstone <showcases/maritimecapstone/doc/index>`.

.. toctree::
   :caption: Learn and experiment
   :maxdepth: 1

   doc/src/users-guide/at-sea
   install
   Tutorial <tutorials/maritime/doc/index>
   User guide <doc/src/users-guide/ch-maritime>
   Showcases <showcases/maritime/index>
   Researcher’s guide <doc/src/researchers-guide/index>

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
