An autonomous fleet recovers after lost bids
============================================

You can see three autonomous underwater vehicles (AUVs) on the map. You
know how far each has to travel. You could assign the jobs yourself. At 3
s, after a whole round of lost bids, none of the vehicles will commit. What
can you see that they can’t?

Watch two rounds of the same allocation process. At each decision,
check which rows of the cost table each vehicle actually received.
The evaluator can see the entire fleet even when a vehicle has
heard only its own bid.

A **bid** is the cost of reaching a task. On each vehicle
:ned:`CooperativeFleetTaskApp` computes a row of costs, one per task. The
vehicles start 2 m apart at a depth of 10 m. They exchange rows over
:ned:`AcousticInterface`. One neighbour can hear a bid that the other misses.
Check for a complete table at each vehicle before counting how many commit to
a task.

.. figure:: ../maritimecooperation/doc/fleet-scenario.svg
   :width: 100%
   :align: center
   :alt: One vehicle broadcasts its bid over the acoustic channel to two peers.

   Three-AUV acoustic bidding scenario in ``FleetTaskRecovery``.

.. video:: ../maritimecooperation/doc/fleet-recovery.mp4
   :width: 100%
   :align: center

``FleetTaskRecovery``, run 0. Each pair of lines represents one broadcast to two peers. Times at the
receiving vehicles mark bids accepted by their applications. The replay gives
each step equal screen time.

What to watch
-------------

At 1, 1.5 and 2 s the vehicles transmit under high noise. None accepts a peer bid. At
3 s all hold position. The second round starts at 16 s. Count six accepted rows
before the decision at 18 s, when vehicles 0, 1 and 2 take tasks 0, 1 and 2
respectively.

.. _try-the-comparison:
.. _maritime-fleet-cmdenv:

Run the fleet in Cmdenv
-----------------------

Start in the ARDORA root with release builds of both libraries and
the OMNeT++, INET and ARDORA environments loaded.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   ardora --release -u Cmdenv -f fleet-tasks.ini -c FleetTaskRecovery \
       -r 0 --result-dir="$results"

Run FleetTaskAsymmetricLoss. Count vehicles that commit in the first round using
taskSelected. A value of −1 means hold. Use bidReceived to count accepted peer bids,
since raw UDP counts can include local copies.

To inspect the events behind the replay, append ``--record-eventlog=true``
and ``--eventlog-options=message,module`` to the simulation command.
In the results directory, compare the ``fleetBid`` wireless sends in the event
log with ``bidReceived`` and ``taskSelected`` in the vector file.

This configuration switches to scheduled acoustic noise. OMNeT++ reports
the inherited constant noise power setting as unused.

Explore :doc:`../maritimecooperation/doc/fleet-autonomy` or :doc:`choose another demonstration <index>`.
