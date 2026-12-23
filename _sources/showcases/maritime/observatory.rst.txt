A seabed observatory reports to shore
=====================================

Where does the underwater link end? Two instruments send temperature records to a
surface buoy. A shore station receives a new packet for each forwarded record.

Follow the pair ``(sourceId, sequence)`` across the buoy. The buoy
creates a new packet for the Ethernet link, so its packet identifier
can change. The original sampling time travels with the record.

.. figure:: ../maritimegateway/doc/media/qtenv-maritimegateway.png
   :width: 100%
   :alt: A moving survey vehicle and fixed instrument share an acoustic path to a buoy connected to shore by Ethernet.

   Find the moving survey vehicle and the fixed sensor. Both depend
   on the same buoy. A wait there can delay both streams.

.. video:: ../maritimegateway/doc/maritimegateway-packets.mp4
   :width: 100%
   :align: center

``DirectPathUdp``, run 0. Follow two rounds from the survey vehicle and the fixed sensor. Look for a
separate Ethernet transmission after each acoustic reception at the
buoy.

What to watch
-------------

The first acoustic report starts at 2 s. A neighboring receiver can hear the signal
without delivering the record to shore. Match the instrument and sequence number
across both hops. The full run sends four observations per instrument.

Try the comparison
------------------

With the release build and the OMNeT++, INET and ARDORA environments loaded,
start from the repository root.

.. code-block:: shell

   cd showcases/maritimegateway
   results=$(mktemp -d)
   echo "$results"
   ardora --release -u Cmdenv -f omnetpp.ini -c DirectPathUdp \
       -r 0 --result-dir="$results"

Run BufferedSurface with the same repetition. The shore link stays closed until 20 s.
Compare arrival times and delivered counts to distinguish waiting in the buoy from
loss underwater.

Explore :doc:`../maritimegateway/doc/index` or :doc:`choose another demonstration <index>`.
