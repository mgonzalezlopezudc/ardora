.. _ug:cha:bundles:

Delay-tolerant networking and the Bundle Protocol
=================================================

.. image:: ../chapter-art/users-guide/ch-bundles.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey ship has rounded a headland since leaving the mooring. It can now forward the stored reading to shore.

At 5 s a survey vessel picks up a reading taken at 1 s. At 25 s the vessel
comes within radio range of the coast. Draw the network at either instant
and you’ll find a missing link. The reading can still get through.

Would it still get through if the vessel made the same two visits in
reverse order?

**Put the encounters on a timeline.** Check their order, the gaps between
them and how much data each can carry. Then configure Bundle Protocol
agents in ARDORA to see which node holds the reading during each gap.

A route through time
--------------------

The vessel stores the reading and carries it to the next **contact**,
a time interval when it can send data to another node. The vessel waits
20 s, but the reading is already **24 s old** when that contact opens.
If the operator needs a reading less than 15 s old, the vessel is too
late before it sends a single bit.

Test your route with one change. Move the shore contact to 5 s and the
pickup to 25 s. Both links still work, but the vessel now needs another
visit to shore. Check whether the reading can survive until then.

.. figure:: maritime/contacts.svg
   :width: 100%
   :alt: A bundle created at 1 s crosses at 5 and 25 s. A 15 s lifetime ends before the second contact.

   Cover the link to shore and follow the first arrow. At 15 s,
   which node must still have a copy? Now uncover the second link.
   A bundle created at 1 s with a 15 s lifetime has already expired.

This is **store-carry-forward** delivery. In delay-tolerant networking
(DTN), each hop can end with a long stay in storage. The **Bundle
Protocol version 7** (BPv7, RFC 9171) groups application data and
delivery information into a *bundle*. Its destination endpoint ID
(EID) names the intended recipient. Its creation time and lifetime
limit how long it may travel.

Keep two clocks in mind. In the diagram, sampling and bundle creation
happen together. If the instrument instead held the reading until 5 s
before creating the bundle, the bundle would be 20 s old at 25 s.
The reading would still be 24 s old. Forwarding an existing bundle
does not restart either clock. See :doc:`freshness` for what the
operator can actually use.

How often does the ship come by?
--------------------------------

Two ships each offer two brief pickups per hour. One visits at
00 and 30 minutes past every hour. The other visits at 00 and 10.
If the sensor samples at a random instant, which schedule gives
the shorter average wait?

For the evenly spaced visits, the wait ranges from zero to 30 minutes
and averages **15 minutes**. In the second schedule a sample is five
times as likely to fall in the 50-minute gap as in the 10-minute gap.
Within each gap it waits half the gap on average. Weight by the time
spent in each gap.

.. math::

   \frac{10}{60}\times 5 + \frac{50}{60}\times 25
   \approx 21.7\ \text{minutes}.

The longer gap hurts twice. More samples land in it, and each of
those samples tends to wait longer. The calculation assumes a uniform
sampling time, visits of negligible duration and room for every
waiting sample. A sensor scheduled to sample just before pickup
would see a different wait.

Can the vessel empty the queue?
-------------------------------

A five-second window at 8,000 bit/s carries at most 5,000 bytes
in that direction. One second spent establishing the link leaves
4,000 bytes before headers and retries. These are illustrative
upper bounds. The contact schedule tells you when an agent may submit
data. To check how much got through, inspect transfers at the other end.

The layer that carries a bundle over one hop is called a **convergence
layer**. Its adapter translates the bundle agent's request into, for
example, a UDP datagram or a transfer over a TCP connection. The next
hop can use a different adapter. This is why the destination EID stays
with the bundle while the IP addresses can change.

Bundle delivery in ARDORA
-------------------------

:ned:`BundleProtocolAgent` keeps admitted bundles in ``BundleStore``
until it can forward them or they expire. For a UDP hop,
:ned:`BundleUdpCla` schedules a submission. Check three separate
events in the next experiment. Did the source submit the bundle?
Did the relay store it? Did the application at shore accept it?

A sensor, a relay and a shore sink
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Run ``Delivered`` and ``Expired`` in ``showcases/dtncollection``.
Both networks use wired point-to-point (PPP) links. The relay has
IPv4 forwarding disabled. A datagram addressed to the relay ends
there. For a bundle to reach shore the relay's agent has to store
it and arrange a new transfer. Compare delivered and expired counts
and the bytes still in storage at all three nodes.

.. figure:: maritime/dtn-collection-scenario.svg
   :width: 100%
   :align: center
   :alt: Three-node DTN collection scenario from Sensor through Contact 1 (5-10 s) to Relay with IPv4 forwarding off and BundleStore, then through Contact 2 (25-30 s) to Shore Sink, paired with UDP 93 B path MTU and TCPCLv4 19 B Segment MRU framing breakdowns.

   Running scenario in ``showcases/dtncollection`` (top) and the wire framing
   limits checked along the path for UDP convergence and TCPCLv4 sessions
   (bottom).

.. code-block:: ini

   *.sensor.app[0].peers = "relay%ppp0 9020 93"
   *.sensor.app[0].routes = "dtn://sink/app 0"
   *.sensor.app[0].contacts = "0 5 10"

Read the three settings together. Peer ``0`` is the relay's ``ppp0``
address on UDP port ``9020``. The route sends bundles for
``dtn://sink/app`` to that peer. The contact lets the sensor transmit
to the relay from 5 to 10 s.

**Will the bundle fit?** The last number in ``peers``, 93, is the path
maximum transmission unit (MTU) in bytes. It covers the whole IP
datagram. The 59-byte bundle needs 8 bytes for UDP and 20 for IPv4,
so it uses 87 of the 93 bytes. Include PPP framing separately when
calculating transmission time on the wire.

**Will it last?** In ``Expired``, the bundle reaches its 15,000 ms
lifetime at 16.000 s. ARDORA checks bundle age in whole milliseconds
and expires the bundle when its age **exceeds** its lifetime. The first
such instant is **16.001 s**. The second contact opens at 25 s.

Look for ``bundle expiry`` in the event log. Both the sensor and the
relay expire a copy at 16.001 s. Those two events describe one bundle.
An expiry can even follow a successful delivery. Follow the
:doc:`satellite relay </showcases/vdes/constellation/doc/index>`
to see how a copy can remain in storage after another reaches shore.
Count distinct readings at the sink when measuring delivery.

.. figure:: maritime/qtenv-dtncollection.png
   :width: 72%
   :alt: Qtenv canvas of the dtncollection showcase showing sensor, relay, and sink connected across contact-gated links.

   ``Delivered`` in ``showcases/dtncollection`` opened in Qtenv. Although the
   physical PPP links stay attached throughout the run, the bundle agents only
   submit datagrams during configured contact windows.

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
arrival at **5.001696 s**. A relay contact that ended at 5.001 s
would already be gone. A route search has to compare arrival with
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

Bound storage, fragmentation, and status reports
------------------------------------------------

A relay can have room for the bytes of a new bundle but no room for
another entry in its index. It can also have ample storage and still
be unable to fit the bundle into one outgoing packet. Check those
limits separately before changing the contact schedule.

Storage quotas and residence limits
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If :ned:`BundleProtocolAgent` refuses a new bundle, check which
resource ran out.

* ``maxRecords`` limits the number of live bundles. A burst of small
  readings can reach this limit with space left for more bytes.
* ``maxStoredBytes`` limits the serialized bundle bytes in storage.
  A few large bundles can fill that space.
* ``maxTombstones`` limits the identities retained for duplicate checks.
  This includes both live bundles and retired ones whose identities
  the agent still remembers.

A local **residence limit** bounds the time a bundle can spend at one
relay. It leaves the lifetime encoded in the bundle unchanged. For
static UDP forwarding, use ``deleteOnNoKnownRoute`` for a missing next
hop and ``deleteOnNoTimelyContact`` for a contact that opens too late.

Status reports and bundle fragmentation
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

To trace reception, forwarding, delivery or deletion, enable the
corresponding status report at the agent and request it at the producer.
Each report travels as a bundle. If no report comes back, check the
return route before concluding that the original transfer failed.

For small path MTUs, start with a working whole-bundle transfer.
Set ``fragmentPayloadBytes`` at the sender and check that each fragment
fits after encoding. At the destination, ``maxReassemblyBytes`` must
accommodate the **entire** original application data unit (ADU).
Check profile support before adding refragmentation, Hop Count or
Previous Node blocks.

Reliable convergence over TCP (TCPCLv4)
---------------------------------------

When an intermittent maritime link supports TCP (for example, a vessel docking
at a pier or a high-rate surface backhaul), exchange
bundles via :ned:`BundleTcpCla` using **TCPCLv4 (RFC 9174)**. Two negotiated
limits govern every session:

* **Segment MRU (segment limit):** Maximum bytes carried in a single TCPCL
  ``XFER_SEGMENT`` message. A 59-byte bundle crossing a 19-byte segment limit
  splits into four segments (:math:`\lceil 59 / 19 \rceil = 4`).
* **Transfer MRU (transfer limit):** Maximum total bundle size a peer will
  accept. A 58-byte transfer limit causes the peer to refuse a 59-byte bundle
  before transfer even begins.

With the OMNeT++ build tools and a release library ready, run ``sh
showcases/dtncollection/run_contacts.sh tcpcl`` from the ARDORA root. Open the
temporary directory printed by the script. Compare cases ``0`` and ``1`` to
see one bundle travel in different numbers of segments. Case ``5`` shows a
refused transfer. Cases ``14`` and ``15`` show how the receiver puts fragments
back together. The :doc:`TCPCL walkthrough
</showcases/dtncollection/tcpcl/doc/index>` also covers idle timeouts and
keepalives.

When can the sender know that the bundle arrived?
--------------------------------------------------

Run ``Gap`` in ``showcases/maritimeltp``. The Licklider Transmission
Protocol (LTP) adapter sends one complete bundle at 2 s. The link closes
at 2.05 s while the packet is in flight. The sink delivers the reading
at 2.101 s. Its reception report has to wait until the link reopens
at 8 s. Compare ``deliveredAtNs`` at the sink with ``ltpConfirmedAt``
in seconds at the sender.

In ``UnannouncedGap`` the physical outage is identical. Without advance
notice the sender keeps its timer running. It submits two more copies
and never receives confirmation. The sink still delivers the reading
once. The wired test link isolates contact timing.

Which bytes does LTP repeat?
----------------------------

Compare ``Segmented`` with ``Repair``. The sender splits the 59-byte
bundle into four segments. The last asks the receiver to report which
bytes arrived. In ``Repair`` the link corrupts the second frame. The
receiver claims bytes 0–15 and 32–58. Only bytes 16–31 travel twice.
Check ``ltpDuplicateBlockBytes`` at the sender and ``ltpDelivered`` at
the receiver. The latter counts complete blocks handed to BPv7.

In ``ConcurrentRepair`` two bundles travel in separate sessions to the
same peer. One session finishes while the other repairs two gaps.
Run ``python3 showcases/maritimeltp/check.py`` from the ARDORA root
and inspect ``ConcurrentRepair/sensor.pcap`` under the printed directory.
Follow each session identifier separately. In this experimental
profile each session carries one complete, reliable bundle.

What reaches the relay in a protected transfer?
-----------------------------------------------

Pause the run after the first connection closes. Which parts of
the bundle remain protected while the ship carries it to shore?
The answer depends on where protection begins and ends in the model.

* ``BundleTcpclTls`` sets up a mutually authenticated Transport Layer
  Security (TLS) session between adjacent TCPCL peers. The relay ends
  the incoming session, stores the bundle and opens a separate
  session for the next hop.
* :ned:`BundleSecurity` implements Bundle Protocol Security (BPSec,
  RFC 9172). A **Block Integrity Block** (BIB) authenticates selected
  blocks, for example the primary block and the payload. A **Block
  Confidentiality Block** (BCB) encrypts the payload. The source and
  destination use compatible profiles. The selected protection
  travels with the bundle.

.. figure:: maritime/dtn-security-boundaries.svg
   :width: 100%
   :alt: Architecture diagram contrasting hop-by-hop TCPCLv4+TLS sessions with end-to-end BPSec BIB/BCB protection while a relay updates the mutable Hop Count block.

   Follow the two sessions in the upper path. Both end at a peer.
   On the lower path, follow the protected blocks through the store.
   The relay can still update the Hop Count extension block.

.. admonition:: Why the next hop may need one more byte

   Run ``sh showcases/dtncollection/run_contacts.sh waypoint``.
   The relay increments Hop Count from 23 to 24. In Concise Binary
   Object Representation (CBOR), that integer now takes one more
   byte to encode. Even with the protected data unchanged, the
   outgoing bundle can exceed a limit it met on arrival. Compare
   the encoded sizes at both sides of the relay.

Review the :doc:`waypoint protection
cases </showcases/dtncollection/protection/doc/index>` before combining
security and fragmentation features, and always remember that a successful
transport session alone does not prove end-to-end application delivery.

Follow the same reading into :doc:`ch-observations`. Keep its original
sampling time through every change of packet format, then calculate its age
when shore can finally use it.
