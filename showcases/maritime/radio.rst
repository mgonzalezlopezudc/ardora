AIS and VDES on a shared radio
==============================

Switch off the satellite and terrestrial data requests. In this comparison
each of the three ships still transmits 18 position reports, just as it did
with the requests enabled. How did the busiest ship find time for both?

The Automatic Identification System (AIS) and the other services
of the VHF Data Exchange System (VDES) use the same local equipment.
Compare the traffic with and without VDE data requests. Keep a
separate count for each ship so that one busy station cannot hide
another's silence.

Inside each :ned:`VdesVessel`, :ned:`AisMac` schedules position reports while
:ned:`VdeSatMac` handles satellite traffic. :ned:`VdesTransmissionCoordinator`
decides which local transmissions may proceed. Watch for position reports in
the gaps between data bursts. Disable the VHF data exchange (VDE) requests and
repeat the count. Application-specific messages (ASM) remain enabled in both
runs.

.. figure:: ../vdes/integrated/doc/integrated.svg
   :width: 100%
   :alt: Four service requests share a time axis. Requests from ship 2 finish while the downlink to ship 1 is pending.

   A bar covers the whole request, including waits between bursts.
   Overlapping bars alone do not show simultaneous transmissions.

.. video:: ../vdes/integrated/doc/integrated-packets.mp4
   :width: 100%
   :align: center

``IntegratedVdes``, run 0. Watch the satellite and terrestrial transfers, then identify the AIS position
report and application-specific message (ASM) from ship 2.

What to watch
-------------

The satellite submits a downlink to ship 1 at 100 s. The first panel picks
up the exchange at 132.2 s, when ship 1 transmits a request. In the second
panel, ship 2 submits its ASM at 153 s but begins transmitting at 153.453 s.
Use transmission times to measure channel occupancy. The time since submission
also includes waiting for access.

Try the comparison
------------------

With the release build and the OMNeT++, INET and ARDORA environments loaded,
start from the repository root.

.. code-block:: shell

   cd examples/vdes
   results=$(mktemp -d)
   echo "$results"
   ardora --release -u Cmdenv -f omnetpp.ini -c IntegratedVdes \
       -r 0 --result-dir="$results"

Repeat with run 1. It disables the three extra data transfers together while
preserving AIS reporting and the ASM. This pair cannot isolate the effect of any
single transfer.

Explore :doc:`../vdes/integrated/doc/index` or :doc:`choose another demonstration <index>`.
