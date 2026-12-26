A seabed observatory reports to shore
=====================================

Two temperature readings cross the water. Search the shore log for the
acoustic packets and you’ll come up empty, even when both readings arrive
safely over Ethernet. Where did the packets go?

The acoustic hop ends at the buoy. An application can hold the
record there while the surface service is closed. Watch for the
interval between reception at the buoy and the creation of the
outgoing datagram.

:ned:`MarineObservationSource` gives each reading a source identifier,
sequence number and sampling time. :ned:`MarineObservationGateway` queues the
reading and later creates a new packet. Look up the original pair ``(sourceId,
sequence)`` at :ned:`MarineObservationSink`. A packet identifier can change at
the buoy. The sampling time should stay the same.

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
