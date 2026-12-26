Underwater navigation and packet forwarding
===========================================

The relay gets a better estimate of its depth and stops forwarding packets.
Put the bad estimate back and the readings start arriving again. Before you
discard the better fix, check the depth the sender wrote into the packet.

Depth-based routing compares the relay's estimate with the depth
in the received packet. A receiver can make the correct comparison
using an incorrect starting depth. Check both numbers before
interpreting the delivery count.

The seabed source is 120 m deep but announces a depth of only 34 m.
The relay is at 90 m. Should it forward? From the true positions it
would advance the packet 30 m toward the surface. From the packet
header it would take it 56 m deeper. Four fixed acoustic beacons help
the relay estimate its own position. They cannot correct the source's
claim.

:ned:`RuntimeRangePositionEstimator` uses distances to the beacons to locate
the relay. :ned:`RuntimeDepthAdapter` supplies its estimated depth to
:ned:`UnderwaterDbr`, the depth-based routing module. Check the sign of the
depth difference at that decision, then look for a transmission by the relay.
A copy received directly from the source at the sink would tell you nothing
about that decision.

.. figure:: /doc/src/users-guide/maritime/dbr-depth-bias-scenario.svg
   :width: 100%
   :align: center
   :alt: Depth-bias scenario comparing DbrIdeal, DbrReplayBias, and DbrLive alongside the four-module live-depth pipeline.

   Scenario geometry and live-depth module pipeline behind ``DbrLive`` and
   ``DbrReplayBias``.

.. video:: ../underwaterranging/doc/underwaterranging-packets.mp4
   :width: 100%
   :align: center

``DbrLive``, run 0. Follow the first two anchor exchanges. Compare observation 0 with observation 1
at the relay and at the sink.

What to watch
-------------

The first valid fix arrives at 2.562 s. The clip shows only the beginning of the run.
Across all four observations, only 1 and 3 arrive. Look for an available fix and a
sufficient depth advantage at each forwarding decision.

Try the comparison
------------------

With the release build and the OMNeT++, INET and ARDORA environments loaded,
start from the repository root.

.. code-block:: shell

   cd showcases/underwaterranging
   results=$(mktemp -d)
   echo "$results"
   ardora --release -u Cmdenv -f omnetpp.ini -c DbrLive \
       -r 0 --result-dir="$results"

Compare DbrReplayBias with DbrLive. The biased depth delivers all four observations.
Delivery alone would reward an incorrect depth estimate. For a moving vehicle,
continue with :doc:`sensor fusion <../underwaterranging/doc/fusion>`.

Explore :doc:`../underwaterranging/doc/index` or :doc:`choose another demonstration <index>`.
