41. Scheduling contacts and selecting routes
============================================

.. image:: ../chapter-art/users-guide/scheduling.webp
   :class: chapter-art
   :width: 100%
   :alt: Two vessels on different courses pass a moored buoy near the entrance to a winding Galician harbour.

A vessel is alongside the buoy now. Its next chance to send to shore
may be too late. Would you still pay for an acoustic upload? Work
backwards from the delivery deadline and ask what the buoy actually
knows about the vessel's itinerary.

Four constraints on a route
-----------------------------

Draw a bar for each directed contact. Mark the earliest moment the
complete bundle can reach each relay. Erase any part of the next bar
that lies before that moment. Subtract setup and waiting time, then
check whether the encoded bytes fit. Finally compare arrival at the
destination with the lifetime and the application deadline. An open
link in the reverse direction cannot carry this upload.

.. tip:: How many bundles can a contact carry?

   For a single static UDP contact, the first eligible bundle can leave at
   opening. The closing instant is excluded. With a backlog ready at opening
   and no previous pacing restriction, the upper bound on submissions is
   :math:`\lceil (t_{\rm close}-t_{\rm open})/p \rceil`, where :math:`p`
   is the interval set by ``pacingSeconds``. At one-second spacing, a contact
   from 10 to 12 s allows submissions at 10 and 11 s. Extending it to
   12.1 s adds a third opportunity at 12 s.

   Check observation freshness separately. A record created at contact closure
   has already aged by the revisit gap when the next contact opens.
   :ned:`MarineDtnObservationSink` rejects it if its age at arrival reaches
   ``maxRecordAge``. Allow time for queueing and delivery as well as the gap.
   Bundle lifetime can also limit delivery. Explore both bounds in Section 4 of
   the :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`.

Choose a forwarding policy
--------------------------

At 5 s the sensor can send a bundle to the relay. The relay's next
contact with shore opens at 42 s, after the bundle expires. Would you
spend the energy on the first transmission?

Try answering twice. As the buoy, you can see a vessel ready to receive
and may know nothing of its route. As a planner with the vessel's
itinerary, you can rule out delivery before the first transmission.
Look for the cost of this difference at the sender. Counting only
deliveries at shore will hide it.

Run the four ``Collection`` configurations in ``showcases/dtncollection``,
then repeat each with the ``Late`` suffix. These runs use a **40 s**
lifetime. The bundle starts at 1 s and expires at 41.001 s. The first
contact stays at 5–10 s. The second moves from 25–30 s to 42–44 s.

* ``CollectionStatic`` follows a fixed next hop. The sensor knows when
  it can reach the relay but does not check the relay's onward contact.
* ``CollectionBlind`` offers a copy at each outgoing opportunity.
  The sensor has only one outgoing peer in this topology.
* ``CollectionSpray`` limits replication with four copy credits and
  up to two attempts. Its transfer includes a 24-byte credit header.
* ``CollectionScheduled`` checks the planned contacts along the route.
  The sensor can decline the first transmission if no route arrives
  before expiry.

In run 0, the receiver's agent reports ``delivered = 1`` for every
on-time case and ``delivered = 0`` for every late case. Yet the four
policies put different amounts of data on the first link. Compare
``submittedBytes`` on ``sensor.app[0].cla``.

.. list-table:: Comparing forwarding policies when the onward contact misses expiry
   :header-rows: 1
   :widths: 24 34 18 24

   * - Policy
     - Routing knowledge at sensor
     - On-time delivery
     - Late-run ``submittedBytes`` (excl. UDP/IP)
   * - ``CollectionStatic``
     - Fixed next hop only
     - 1 / 1
     - 59 B (wasted first hop)
   * - ``CollectionBlind``
     - Offers copy to every outgoing peer
     - 1 / 1
     - 59 B (wasted first hop)
   * - ``CollectionSpray``
     - 4 copy credits (+24 B credit header)
     - 1 / 1
     - 83 B (wasted first hop)
   * - ``CollectionScheduled``
     - Full contact plan along the route
     - 1 / 1
     - **0 B** (declines doomed hop)

.. figure:: maritime/dtn-forwarding-policies.svg
   :width: 100%
   :align: center
   :alt: Timeline of a bundle created at 1 s that expires at 41.001 s before Contact 2 opens at 42 s, comparing static, blind, spray, and scheduled DTN policies.

   In the late case the scheduled policy checks the second contact
   before sending at 5 s. The counter measures submitted bytes.
   To quantify battery savings, measure transmit and idle energy too.

A contact plan predicts an opportunity. Multiple sources can still
compete for the same window at the relay.

Scheduled bundle forwarding with a contact plan
-----------------------------------------------

To enable scheduled routing on :ned:`BundleUdpCla`, keep your IPv4 ``peers``
triples, clear static ``routes`` and ``contacts``, and map each peer index in
the same order to a canonical DTN node ID via ``scheduledPeerNodes``:

.. code-block:: ini

   *.sensor.app[0].peers = "relay%ppp0 9020 256"
   **.app[0].routes = ""
   **.app[0].contacts = ""
   **.app[0].cla.scheduledRouting = true
   **.app[0].cla.contactPlanFile = "contacts.csv"
   *.sensor.app[0].cla.scheduledPeerNodes = "dtn://relay/"

Every node uses its own ordered ``scheduledPeerNodes`` mapping while reading
the same contact-plan CSV relative to the run directory. The first two rows of
``showcases/dtncollection/contacts.csv`` look like:

.. code-block:: text

   contact_id,from_node,to_node,open_s,close_s,rate_bps,owlt_s
   collect,dtn://sensor/,dtn://relay/,5,10,1000000,0.001

Read that row as a prediction. A 59-byte bundle plus 28 bytes of
UDP and IPv4 headers takes 696 microseconds to serialize at 1 Mbit/s.
Start at 5 s and add 1 ms of one-way travel. The planner predicts
arrival at **5.001696 s**. An onward contact from the relay that ended
at 5.001 s would already be gone. A route search has to compare arrival with
the next window, even when both links appear on the map.

Follow these modeling rules when authoring contact plans:

* Give every row a unique ``contact_id`` and ensure transmission windows from
  the same sender do not overlap.
* Express ``open_s``, ``close_s``, and one-way light/sound time ``owlt_s`` in
  exact simulation seconds.
* The scheduler budgets logical service time over the encoded bundle plus 28
  bytes of UDP/IPv4 headers. A transfer may finish right at ``close_s``, but
  predicted arrival at the destination must strictly precede bundle expiry.
* Each agent recomputes its route upon receipt. By default it submits each
  retained identity to UDP at most once, even after downstream loss.
* Scheduled routing currently requires synchronized clocks and unprotected,
  unfragmented bundles without mutable forwarding extensions, with TCPCL,
  blind replication, Spray-and-Wait, static deletion and residence limits disabled.

When a planned contact disappears
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose a vessel has collected a reading and the sensor learns that
the vessel will miss its shore contact. The sensor still has the
original bundle. Should it spend another contact sending a copy?

In :ned:`BundleUdpCla`, set ``withdrawnContacts`` to the space-separated
IDs of the contacts this node considers unavailable. A change replaces
the entire list and immediately revises the plan for waiting bundles.
An empty string restores all contacts. For example, a ScenarioManager
event can withdraw the onward contact named ``deliver`` at the sensor.

.. code-block:: xml

   <set-param t="12s" module="sensor.app[0].cla"
              par="withdrawnContacts" value="deliver"/>

This event changes only the sensor's view. Give the relay its own
event if it also learns of the cancellation. The model accepts these
notices as scenario inputs and does not transmit them over the network.

Before the first handoff, the scheduler can select any remaining
feasible path. After handoff, enable one extra attempt at the source
with ``*.sensor.app[0].cla.recoverWithdrawnRoute = true``. The
source must have learned of a withdrawal on the planned onward path
**before that contact opened**. The withdrawal must still apply when
the source sends. Restoring it can cancel a pending recovery.

The alternate path excludes the original first relay, which may
already hold the bundle and suppress a duplicate. The source sends
the same bytes with the original expiry. It still has to meet the
pacing, capacity and peer size limits. A second handoff consumes the
opportunity even if the transfer fails. An ordinary UDP loss without
a withdrawal triggers no recovery.

Compare ``scheduledRecoveries`` at the source with ``delivered`` and
``duplicates`` at the destination in the :doc:`collection showcase
</showcases/dtncollection/doc/index>`. A redundant submission can
cost a full transmission without improving delivery time.

Explain a zero
--------------

Run ``CollectionStaticLate`` and ``CollectionScheduledLate`` in
``showcases/dtncollection``. Cover the sender's counters. Both receiver
agents deliver zero. Now uncover ``submittedBytes`` on the source
adapter. The static route spends 59 bytes on the first hop and the
scheduled route spends zero. A receiver-only comparison hides that
difference.

For a different boundary, run the satellite portion of :doc:`Lab 3
</tutorials/maritime/doc/labs>`. In ``ConstellationTwoPassMissedContact``
two records reach the ground relay. Shore receives the first at
about 110.001 s. The relay later discards its expired local copy.
The second reading is still waiting at the 240 s stop time. Mark
all three events on the timeline. Counting that local expiry as
a lost delivery would give the wrong explanation for the missing
second reading.

What if both a radio link and a scheduled route can meet the deadline?
In :doc:`Chapter 42 <selection>` we have to decide which one to use.
