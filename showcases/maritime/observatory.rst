A seabed observatory reports to shore
=====================================

Where does the underwater link end? Two instruments send temperature records to a
surface buoy. A shore station receives a new packet for each forwarded record.

**Scenario overview.** A seabed sensor and a survey vehicle transmit timestamped
observations acoustically to a surface gateway buoy, which queues and forwards
each record onto a separate shore link while preserving ``(sourceId, sequence)``
and creation time. Review the end-to-end observatory architecture below, watch
the two-hop packet clip, and compare continuous vs. buffered surface links.

.. figure:: /doc/src/users-guide/maritime/observatory-scenario.svg
   :width: 100%
   :align: center
   :alt: End-to-end marine observatory scenario from seabed sensor and underwater relay through a surface gateway buoy to a shore sink.

   End-to-end observatory architecture uniting underwater acoustic hops, a
   surface gateway buoy, and shore delivery.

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
