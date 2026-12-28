VHF Data Exchange System (VDES)
===============================

The ship has the last byte of a satellite download. You move a single
uplink slot and the transfer takes longer, even though the last byte
arrives at exactly the same instant. Whose clock are you reading?

These VHF Data Exchange System (VDES) experiments separate three
intervals. Time the wait for access, the delivery to the receiver
and the return of a confirmation when the service requests one.
Changing the assignment of a single uplink slot can affect the
last interval even after the ship has the file.

For a 3D introduction, follow the setup instructions for
:doc:`North Light <../maritime-osg-vdes/doc/index>` in Qtenv to watch AIS, ASM,
and terrestrial VDE operate concurrently across the same coastal fleet.

.. figure:: vdes-overview.svg
   :width: 100%
   :align: center
   :alt: Two satellites pass over a vessel beyond coastal coverage. A coastal ship can use terrestrial VDE to reach shore.

   Follow the offshore ship through a change of satellite. The ship
   needs a fresh schedule from the next satellite. A ground relay may
   still have to store the data before it can reach shore.

For one request from :ned:`VdeTrafficApp`, find the sending station, request
number and receiving station. :ned:`VdeTerMac` schedules the coastal service
and :ned:`VdeSatMac` handles the satellite service. Stop the receiver’s clock
when its application gets the data. Stop the sender’s clock when it learns the
outcome. The gap between those events is where you can look for a delayed
reply.

Where to start
--------------

* Follow :doc:`a port arrival in A Coruña <coruna/doc/index>` on an electronic
  nautical chart. Watch the shore station receive AIS positions while the ship
  asks about its berth over terrestrial VDE.
* Sail :doc:`out of A Coruña <departure/doc/index>` above a real seabed grid.
  Compare the same water-level report on two displays whose age limits
  differ by one second.
* Open :doc:`terrestrial/doc/index` to watch a ship transition from a
  shore-controlled coastal upload to an autonomous ship-to-ship transfer once
  the shore bulletin expires.
* Open :doc:`satellite/doc/index` to move a LEO satellite out of line of sight
  while holding the application requests fixed, seeing how paging and bulletin
  acquisition dominate transfer latency.
* Open :doc:`constellation/doc/index` to follow a two-satellite LEO
  constellation across consecutive pass handovers with 3D ``VDE-SAT`` sky arcs
  and a BPv7 DTN ground relay.
* Open :doc:`sharing/doc/index` and trace the downlink receipt at
  ``127.992 s`` alongside the unused acknowledgment opportunity at
  ``136.133 s``—demonstrating that a delayed acknowledgment can coexist with a
  completely successful payload delivery.

To follow a decoded VDES observation onward through a multi-bearer coastal
gateway, continue with the
:doc:`adaptive observation gateway <../maritimegatewayvde/adaptive/doc/index>`.

The examples reuse harbor networks from ``examples/vdes``. Start in
``showcases/vdes`` unless the individual page specifies another directory.

.. toctree::
   :maxdepth: 1

   coruna/doc/index
   departure/doc/index
   asmoffloading/doc/index
   terrestrial/doc/index
   adaptation/doc/index
   satellite/doc/index
   constellation/doc/index
   sharing/doc/index
   integrated/doc/index

.. _vdes-showcase-figures:

Reproduce the figures
---------------------

From ``showcases/vdes``, record the seed-set 1 debug traces and generate the
PNG plots with Python and Matplotlib. Compare the receipt times and request
outcomes with the SVG figures in the book. The shared-acknowledgment
timeline also shows the exact RF transmission intervals. Each SVG has a
matching ``.prompt.txt`` file with instructions for recreating the drawing.

.. code-block:: sh

   mkdir -p traces
   for config in AsmOffloading SatelliteTransfer SharedChannels SharedChannelsWithAllocation; do
       for run in 0 1; do
           ardora --debug -u Cmdenv -c "$config" -r "$run" > "traces/$config-$run.log" 2>&1
       done
   done
   ardora --debug -u Cmdenv -c TerrestrialCoverage -r 0 > traces/TerrestrialCoverage-0.log 2>&1
   python plot-performance.py traces
   python plot-sharing.py traces sharing/doc/shared-acknowledgment.png

Each plotted condition represents a single run. To inspect the Qtenv scenes
captured in OMNeT++ 6.5.0, launch ``ardora -u Qtenv`` with the configuration and
run number noted in each figure caption. Remember that canvas icons are
schematic—actual radio propagation always uses the configured geographic
coordinates and trajectories.
