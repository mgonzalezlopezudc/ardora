VHF Data Exchange (VDES)
========================

The receiver has the data, but the ship is still waiting for an
acknowledgment. Did the transfer succeed? The answer depends on which
end of the link you are measuring.

In these VHF Data Exchange System (VDES) examples, trace when the ship
gains access to the channel and when the receiver gets the message.
For an acknowledged transfer, also check when the sender learns that
the data arrived.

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

Where to start
--------------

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

From ``showcases/vdes``, record the seed-set 1 debug traces and regenerate the
comparison plots with Python and Matplotlib. The performance charts extract
application receipts and request outcomes from the logs, while the
shared-acknowledgment timeline reconstructs exact RF transmission intervals.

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
