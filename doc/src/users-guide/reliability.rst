28. Reliability, retransmissions and energy consumption
=======================================================

.. image:: ../chapter-art/users-guide/reliability.webp
   :class: chapter-art
   :width: 100%
   :alt: A battery-powered seabed instrument sends another pulse toward a buoy in rough water.

A retry can recover a lost reading, but it also consumes time and energy.
A receiver can get the same reading twice when its acknowledgement is lost.
Count unique readings at the destination separately from frames transmitted,
acknowledgements and duplicates before deciding whether a retry helped.

Follow one reading
------------------

A source sends reading 7. The receiver decodes it and sends an
acknowledgement, but the source misses the acknowledgement. On timeout the
source sends reading 7 again. If the receiver recognizes the source and
sequence number, it can count one unique reading and one duplicate. The
retry was useful to the sender's confidence but did not add another reading.
Without a matching identifier, a receipt count can overstate delivery.

If independent attempts succeed with probability 0.8, one initial attempt
and one retry succeed with probability :math:`1-(1-0.8)^2=0.96`. This
assumes the retry occurs and the two outcomes are independent. Shared
interference, a persistent outage or a deadline can invalidate that model.
Waiting for an acknowledgement also requires a timeout long enough to cover
both propagation directions, frame durations and processing or access waits.
A premature timeout can generate a retry while the original reply is still
on its way.

Energy is power integrated over time. For a simple accounting example, a
modem transmitting at 4 W for 1 s consumes 4 J in transmission. Listening
at 1 W for 3 s adds 3 J. If one unique reading reaches the receiver, the
modeled radio cost is 7 J per unique delivered reading. A retry that adds
another second of transmission and three seconds of listening raises the
cost to 14 J if no additional unique reading arrives. Include idle and
receive states when comparing policies. Propulsion and other equipment need
separate accounting if they are outside the model.

Test a timeout against propagation
----------------------------------

The :doc:`routing experiment </showcases/underwaterrouting/doc/index>`
compares route discovery with acoustic and default timing. Route discovery
uses control frames before unicast data. In the supplied case a 200 ms
per-hop estimate produces four control frames, whereas a 40 ms default
causes a retry before the first reply arrives and produces six. Both deliver
three readings with the same 0.343 s mean delay. The premature control
retry adds 89 ms of total transmit time. The control timeout is a route
setup example, not a measurement of data retransmission energy.

Run from ``showcases/underwaterrouting`` with AODV enabled.

.. code-block:: sh

   results=$(mktemp -d)
   for config in AodvAcoustic AodvDefaultTimers AodvVoid; do
       ardora --release -u Cmdenv -f aodv.ini -c "$config" -r 0 --result-dir="$results" || exit 1
   done
   python3 summarize.py --aodv "$results"

Compare control frames, unique deliveries and total transmit time. The void
control tests a missing route. If results differ, check that AODV support is
enabled and inspect the request and reply timestamps. Delivery alone cannot
identify an unnecessary retry.

A second experiment in :doc:`reliable docking
</showcases/maritimecooperation/doc/adaptive-reliable-dock>` compares lost
grant controls with retries. Trace grant reception and energy actually
transferred. A grant and a completed charging interval are separate events.

Exercises and sources
---------------------

1. With independent 0.5-success attempts and at most one retry, the chance
   of at least one success is 0.75. If failure persists for the entire
   observation period, independence is a poor assumption.
2. A receiver accepts one reading and later sees an identical source and
   sequence. Count one unique delivery and one duplicate. The sender may
   still have missed its acknowledgement.
3. Run the two AODV timer configurations above and check four versus six
   control frames and three deliveries each. Do not infer radio energy
   without the power and state durations.

Part IV practical work — Find the first extra transmission
----------------------------------------------------------

Return to :doc:`scheduled-access`. Draw the four departures for
``Slots`` and ``Assigned`` in the first phase. Compare two and four
deliveries. Now run the contention portion of :doc:`Lab 2
</tutorials/maritime/doc/labs>`. All three instruments have data
ready at once. How can they separate their attempts when the first
handshake fails? Use the pilot observations and backoff draws to
explain the nine receipts under T-Lohi.

Next follow one source and sequence number in the :doc:`dense relay
comparison <relay-timing>`. Mark both relays' receptions, the first
forward and any cancellation. Flooding uses nine transmissions and
depth-based routing six for the same three unique deliveries. In
your report separate waiting to access a medium from deciding whether
a second copy needs to travel at all.

Save the moving relay for :doc:`ch-underwater`. How does a vehicle
obtain the position that a forwarding rule assumes it knows?
