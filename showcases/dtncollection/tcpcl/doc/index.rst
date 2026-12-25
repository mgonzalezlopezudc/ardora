How does a bundle cross a short TCP connection?
===============================================

A passing vessel opens a TCP connection to a buoy. How much
of the stored reading can the vessel now accept? A connection
can be open even when the bundle exceeds a negotiated limit.

Follow a 59-byte bundle through the TCP convergence layer (TCPCLv4)
in ARDORA. Limit each segment to 19 bytes and the transfer can
finish in four pieces. Limit the whole transfer to 58 bytes and
those same pieces cannot rescue it. Then shorten the contact and
compare segmentation with sending fragments in separate bundles.

In the session test, :ned:`BundleProtocolAgent` hands one encoded bundle to
:ned:`BundleTcpCla`. The receiving adapter collects the pieces and offers the
complete bundle to its own agent. Follow three counts in order. How many
segments crossed the link? How many bundles did the agent accept? How many
original readings reached the application?

.. figure:: tcpcl.svg
   :width: 100%
   :alt: One 59-byte bundle can cross a session in a single segment or in four segments of 19, 19, 19 and 2 bytes. A separate example fragments five application bytes into three bundles.

   The top two rows count encoded bundle bytes inside TCPCLv4 segments; the
   bottom row counts raw application bytes prior to bundle encapsulation.

.. video:: tcpcl-packets.mp4
   :width: 100%
   :align: center

``BundleTcpSession``, case 1. Four TCPCL segments carry 19, 19, 19 and 2
bundle bytes. Each returns a transfer acknowledgment. The durations include
framing on the link.

Following four protocol boundaries
----------------------------------

A Bundle Protocol agent holds an application data unit in storage until a
contact opens, then submits the serialized bundle to a convergence layer
adapter tailored to the underlying transport. Here, the TCP Convergence Layer
Protocol version 4 (TCPCLv4) negotiates a session with its peer over TCP.

Four distinct boundaries separate transmission from application usability:

1. **TCP byte stream:** TCP delivers an ordered stream of bytes without
   preserving message boundaries, so a single socket read may return part of a
   segment or bytes spanning multiple messages.
2. **TCPCLv4 framing and acknowledgments:** TCPCLv4 restores message boundaries
   by slicing a bundle of size :math:`S` into segments bounded by the peer's
   Segment Maximum Receive Unit (MRU) :math:`M_{\text{seg}}`, while enforcing a
   whole-bundle Transfer MRU :math:`M_{\text{xfer}}` and returning per-transfer
   acknowledgments.
3. **Bundle agent admission:** Even after TCPCLv4 completes a transfer, the
   receiving bundle agent must have sufficient storage and valid lifetime to
   accept the bundle.
4. **Application reassembly:** If an application record was fragmented across
   multiple bundles, the application cannot consume it until all fragments
   arrive and are reassembled.

Running the session cases
-------------------------

Start in the ARDORA root with release builds of both libraries and the
OMNeT++, INET and ARDORA environments loaded. The
following command extracts the native session fixture into a fresh temporary
directory, compiles its example endpoints, and verifies the expected scalar
outcomes. The printed path holds the generated network, configuration, and
scalar files:

.. code-block:: sh

   sh showcases/dtncollection/run_contacts.sh tcpcl

The suite runs ``tests/protocol/dtn/BundleTcpSession.test``, where each
numbered case is a controlled intervention rather than a random sample. Begin
by comparing ``case-0.sca`` and ``case-1.sca``: both deliver one bundle and
acknowledge one transfer, yet they exercise very different framing behavior.

Separating segmentation from refusal
------------------------------------

When a bundle of encoded size :math:`S` crosses a TCPCLv4 session with segment
MRU :math:`M_{\text{seg}}`, the sender splits it into

.. math::

   N_{\text{seg}} = \left\lceil \frac{S}{M_{\text{seg}}} \right\rceil

segments, provided the bundle satisfies the whole-transfer admissibility bound
:math:`S \le M_{\text{xfer}}`.

In case 0, the receiver permits a 59-byte segment (:math:`M_{\text{seg}} = 59`),
so the 59-byte bundle travels in one segment. In case 1, the receiver restricts
:math:`M_{\text{seg}} = 19\text{ B}`, yielding
:math:`N_{\text{seg}} = \lceil 59 / 19 \rceil = 4` segments—three full 19-byte
segments (57 bytes) followed by a final 2-byte segment—and recording
``receivedSegments 4``. Although the receiver's TCP socket reads only 7 bytes
at a time, TCPCLv4 framing cleanly reconstructs the 19-byte segments regardless
of how the stream reads align.

By contrast, **case 5** restricts the **Transfer MRU** to
:math:`M_{\text{xfer}} = 58\text{ B}`. Because S = 59 > 58, no amount of
segmentation can make the bundle eligible; the sender records zero sent
segments. In **case 2**, the transfer is permitted on the wire, but the
receiving bundle agent has only 1 byte of storage—causing a rejected transfer
at the bundle layer with no acknowledgment.

Putting a clock on the transfer
-------------------------------

Two runs can both end with an empty receiver for entirely different reasons.
Connection setup begins after a 2 s delay:

* In **case 6**, the bundle has only a 100 ms lifetime, so the sending bundle
  agent expires it in storage long before the TCP connection even starts and
  sends zero segments.
* In **case 4**, a 1 ms session timeout aborts session establishment, producing
  a transport-level failure with no delivery.

Similarly, **cases 7 and 9** hold the keepalive parameters fixed while doubling
the one-way link delay from 600 ms to 1,200 ms. Case 7 completes and
acknowledges the transfer, whereas case 9 triggers a receiver idle timeout and
delivers nothing. To a coarse inactivity timer, a slow link is
indistinguishable from a stalled peer—and these cases isolate session failure
without assuming automatic resumption of a partial transfer.

Counting delivered application records
--------------------------------------

Bundle-level acknowledgments still do not equal application-level delivery when
fragmentation is in play. **Cases 14 and 15** split a 5-byte application record
into three fragments of 2, 2, and 1 byte, each traveling as an independent
bundle. With 5 bytes of reassembly capacity (case 14), all three transfers are
acknowledged and one complete application record is delivered. With only 4
bytes of reassembly capacity (case 15), the receiver cannot accommodate the
declared 5-byte record and rejects all three fragments.

Continue to :doc:`../../protection/doc/index` to see how even a single-byte
header expansion at an intermediate relay can trip a downstream size boundary.
