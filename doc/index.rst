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

Two questions run through this book
------------------------------------

**Where is the ship now?** A coast station has a position report that
is half a minute old. To interpret it, you need to know how a ship
moves with the tide, how ships share a channel and what the receiver
can infer when a report goes missing.

**How fresh is the reading ashore?** A sensor below that ship has a
different problem. It must get the reading through the water, find
a relay and sometimes wait for a connection. At the end of the book
you will compare two services that deliver every reading and decide
which one keeps the display up to date for longer.

Start with :doc:`doc/src/users-guide/at-sea`. We assume you know the
basics of digital communication. You can work through the diagrams
and calculations without installing a simulator. For a quick
experiment on paper, :doc:`choose an antenna height for a ship
30 km offshore <doc/src/users-guide/horizon>`. To try one on
screen, :doc:`move a buoy until the second packet arrives first
<doc/src/users-guide/sharing>`.

* **For a first run**, :doc:`install ARDORA <install>` and work through
  the :doc:`tutorial <tutorials/maritime/doc/index>`. Find the missing
  reading in Step 2 before moving on to energy and storage.
* **For the full story**, follow the :doc:`user guide <doc/src/users-guide/ch-maritime>`
  in order. To study just one environment, start with
  :doc:`doc/src/users-guide/chart` or :doc:`doc/src/users-guide/water-column`.
  The :doc:`glossary <tutorials/maritime/doc/learning-map>` covers both.
* **For an experiment of your own**, try a prediction in the
  :doc:`explorer <tutorials/maritime/doc/explorer>`, find a
  :doc:`showcase <showcases/maritime/index>` and use the
  :doc:`researcher’s guide <doc/src/researchers-guide/index>` to judge
  what the result can establish.

.. toctree::
   :caption: Read the book
   :maxdepth: 1

   doc/src/users-guide/at-sea
   install
   Tutorial <tutorials/maritime/doc/index>
   User guide <doc/src/users-guide/ch-maritime>

.. toctree::
   :caption: Practise and investigate
   :maxdepth: 1

   Physics explorer <tutorials/maritime/doc/explorer>
   Three labs <tutorials/maritime/doc/labs>
   Autonomous survey <tutorials/maritime/doc/autonomous-survey>
   Learning map and glossary <tutorials/maritime/doc/learning-map>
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
