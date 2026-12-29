.. _ug:cha:bundles:

40. Delay-tolerant networking and the Bundle Protocol
=====================================================

.. image:: ../chapter-art/users-guide/bundle-relay.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey launch passes behind a rocky headland, carrying stored readings out of contact with the buoy.

A survey vessel takes a reading aboard at 5 s. The crew expects
radio contact at 25 s. What must the vessel keep when the link
to the buoy closes? It needs the bytes, a destination it can use
on the next network and a limit on how long to carry them.

This is **store-carry-forward** delivery. In delay-tolerant networking
(DTN), each hop can end with a long stay in storage. The **Bundle
Protocol version 7** (BPv7, RFC 9171) groups application data and
delivery information into a *bundle*. Its destination endpoint ID
(EID) names the intended recipient. Its creation time and lifetime
limit how long it may travel.

The :doc:`contact diagram <contacts>` starts with a sample at 1 s
that reaches the vessel at 5 s. Its next link opens at 25 s.

Keep two clocks in mind. In the diagram, sampling and bundle creation
happen together. If the instrument instead held the reading until 5 s
before creating the bundle, the bundle would be 20 s old at 25 s.
The reading would still be 24 s old. Forwarding an existing bundle
does not restart either clock. See :doc:`Chapter 43 <freshness>` for what the
operator can actually use.

The layer that carries a bundle over one hop is called a **convergence
layer**. Its adapter translates the bundle agent's request into, for
example, a UDP datagram or a transfer over a TCP connection. The next
hop can use a different adapter. This is why the destination EID stays
with the bundle while the IP addresses can change.

Bundle delivery in ARDORA
-------------------------

:ned:`BundleProtocolAgent` holds admitted bundles in ``BundleStore``.
An agent can retain a copy after forwarding it. For a UDP hop,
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
   :alt: The sensor can send to the relay from 5 to 10 s. The relay can send to shore from 25 to 30 s. The lower panel shows how a 59-byte bundle fits in a UDP datagram or crosses a TCPCLv4 session.

   Follow the two arrows in panel A. The first contact closes at
   10 s and the next opens at 25 s. What must the relay keep during
   those 15 seconds? In panel B, start with the UDP example on the
   left. We will return to the purple segments when we switch to TCP.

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
accommodate the **entire** original application data unit (ADU)
plus one serialized copy of each retained private block.

For example, suppose a suffix arrives first with a 14-byte replicated
block and a five-byte ADU length. The receiver reserves 19 bytes.
When the first fragment arrives with an additional 13-byte block, the
total rises to 32 bytes. A 31-byte limit leaves the suffix waiting for
a compatible first fragment. Inspect ``peakReassemblyBytes`` and the
refusal count together to diagnose this case.

A relay can split an eligible incoming bundle or fragment with
``forwardFragments`` and ``refragmentPayloadBytes``. A replicated
private block travels on every child. Other private blocks stay with
offset zero. This profile accepts opaque types 192–255 with CRC-16
or CRC-32C and requires matching replica bytes. It excludes secured
fragments and mutable forwarding extensions.

Reliable convergence over TCP (TCPCLv4)
---------------------------------------

A vessel alongside a pier may have a TCP connection to shore.
``BundleTcpCla`` uses the TCP convergence-layer protocol, version 4
(TCPCLv4, RFC 9174), to carry bundles over that connection. Each
peer advertises two limits. MRU means **maximum receive unit**.

* The **segment MRU** limits how much bundle data fits in one
  ``XFER_SEGMENT`` message. A 59-byte bundle and a 19-byte limit
  give four segments carrying 19, 19, 19 and 2 bytes.
* The **transfer MRU** limits the whole transfer. If the peer
  advertises 58 bytes, the sender cannot send that 59-byte bundle.
  Making smaller segments cannot help.

With a release build, run ``sh showcases/dtncollection/run_contacts.sh tcpcl``
from the ARDORA root. Open the temporary directory printed by the
script. Compare cases 0 and 1 for segment counts. Then compare two
ways to end up with an empty receiver.

* In case 5 the advertised transfer limit stops the sender. It
  transmits **zero segments**.
* In case 2 the transfer fits the advertised limit. The receiving
  agent has only one byte of storage and rejects the transfer.

Cases 14 and 15 show fragment reassembly. The :doc:`TCPCL walkthrough
</showcases/dtncollection/tcpcl/doc/index>` also covers idle timeouts
and keepalives.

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
security and fragmentation features, and check delivery at the destination application after the last
transport session closes.

Check the two deadlines
-----------------------

A sensor samples at 1 s. A gateway creates a bundle at 2.1 s. The
laboratory refuses any reading aged 3.5 s or more. At what instant
does the reading expire? It expires at 4.5 s. The gateway has just
2.4 s left when it creates the bundle. Giving it another 3.5 s in
storage cannot extend the laboratory's acceptance interval.

Compare the rules in `RFC 9171, sections 4 and 5
<https://www.rfc-editor.org/rfc/rfc9171.html>`_ with the observation
deadline in :doc:`tutorial Step 4 </tutorials/maritime/doc/index>`.
The application and bundle agent have separate reasons to reject
data. Next, :doc:`Chapter 41 <scheduling>` looks for a useful route before the
first transmission consumes energy.

Trace a bundle across several contacts
--------------------------------------

.. _a-route-through-time:
.. _how-often-does-the-ship-come-by:
.. _can-the-vessel-empty-the-queue:

:doc:`Estimate the wait for a vessel and the size of its backlog <contacts>`.

.. _choose-a-forwarding-policy:
.. _scheduled-bundle-forwarding-with-a-contact-plan:
.. _when-a-planned-contact-disappears:

:doc:`Plan a route and reconsider it when a contact disappears <scheduling>`.

.. _when-can-the-sender-know-that-the-bundle-arrived:
.. _which-bytes-does-ltp-repeat:

:doc:`Determine what a sender can prove about delivery <confirmation>`.
