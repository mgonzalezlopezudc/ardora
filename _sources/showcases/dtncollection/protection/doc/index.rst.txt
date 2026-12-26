Which parts of a bundle change at a relay?
==========================================

The bundle that arrives at shore differs from the one the sensor sent. It
has to. The vessel that forwarded it incremented the Hop Count. How can
shore tell whether the measurement itself made the trip intact?

The bundle contains separate blocks. Follow the source's choice
of protected blocks through a relay that has no key for the
measurement. Check two things at the second contact. Can the
relay update the hop count, and does the resulting bundle still
fit on the next link?

.. figure:: protection.svg
   :width: 100%
   :alt: A 207-byte protected bundle reaches a relay. Incrementing the hop count from 23 to 24 makes the forwarded bundle 208 bytes. Shore verifies the original protected blocks.

   The UDP waypoint experiment protects the primary block and payload with
   BPSec while leaving the mutable Hop Count block alongside them. The relay
   forwards the bundle without holding a verification key.

.. video:: protection-packets.mp4
   :width: 100%
   :align: center

``BundleWaypoint``, case 0. The relay increments the hop count from 23 to
24. Watch the encoded bundle grow by one byte between the two
transmissions.

Deciding what travels through storage
-------------------------------------

A sensor sends one reading to a ship. Later the ship opens a separate
connection to shore. A check on the second connection alone can tell shore
what the ship sent. How can shore check what the sensor originally wrote?

In this experiment :ned:`BundleProtocolAgent` forwards the reading and updates
a separate counter for the number of hops. :ned:`BundleSecurity` applies
Bundle Protocol Security (BPSec) to selected blocks. The check on the reading
travels with the bundle while it waits on the ship. Compare the verification
result at shore with the **encoded byte count** at the relay. The reading can
pass its check even when the counter makes the bundle too large for the next
contact.

* A **Block Integrity Block (BIB)** carries cryptographic verification results
  (such as an HMAC) over selected target blocks. Here, the primary block
  (which identifies the bundle and fixes its lifetime) and the payload block
  (which holds the application data) are integrity-protected so the destination
  can verify both. Because BPSec operates block-by-block, the relay can preserve
  their exact wire representations while freely updating the unprotected Hop
  Count extension block.
* A **Block Confidentiality Block (BCB)** provides authenticated encryption
  when payloads must also remain unreadable to intermediate relays. Whereas a
  BIB leaves protected blocks legible in transit and in storage, a BCB hides
  their plaintext—keep this distinction in mind when inspecting the separate
  confidentiality checks below.

Predicting the size at the second contact
-----------------------------------------

At 1.2 s, the scripted source sends a 207-byte protected bundle whose initial
Hop Count is 23; the relay's next contact opens at 1.5 s. Bundle Protocol
version 7 encodes header fields in Concise Binary Object Representation
(CBOR), where unsigned integers use a variable-length encoding:

.. math::

   \text{len}_{\text{CBOR}}(n) =
   \begin{cases}
   1\text{ byte}, & 0 \le n \le 23 \\
   2\text{ bytes}, & 24 \le n \le 255
   \end{cases}

Values up to 23 fit directly into the 5-bit additional-information field of the
initial CBOR byte, whereas 24 requires a separate trailing argument byte.
Incrementing the Hop Count from 23 → 24 therefore expands the
serialized bundle by ΔS = +1 B, turning the 207-byte
incoming bundle into a 208-byte outgoing bundle even though the application
payload is still a single byte.

Start in the ARDORA root with release builds, the OMNeT++ build tools
and OpenSSL development files. The helper builds the waypoint fixture
in a temporary directory. Run the waypoint tests and the independent
wire verifier.

.. code-block:: sh

   sh showcases/dtncollection/run_contacts.sh waypoint
   python3 doc/project/evidence/protocol/bpv7/verify_bpsec_waypoint.py --openssl

The first command executes nine simulation cases; the second independently
validates the encoded CBOR/BPSec structures. Inspect ``case-0.sca`` in the
printed output directory to confirm that one authenticated application delivery
completes the journey.

Locating the first point of failure
-----------------------------------

Because a bundle crosses admission, storage, outgoing framing, and final
verification boundaries in sequence, pinpointing *where* a run fails requires
reading the counters in order:

* **Case 1 (Outgoing MTU boundary).** The relay accepts the 207-byte incoming
  bundle, but its outgoing submission limit is also 207 bytes. After the
  23 → 24 hop-count increment, the 208-byte bundle exceeds the limit
  before any frame hits the wire—look for ``refusedSize 1`` at the outgoing
  convergence layer.
* **Case 7 (Storage residence expiry).** A 100 ms residence limit expires well
  before the 1.5 s contact opens. The relay records one accepted bundle and
  207 expired bytes; the outgoing size limit is never even tested.
* **Case 6 (Policy rejection at destination).** The receiving agent rejects the
  waypoint Hop Count profile. The relay successfully forwards the 208-byte
  bundle, yet the destination refuses it—demonstrating that observing a
  transmission at the relay never guarantees acceptance at shore.

Comparing the scope of protection
---------------------------------

The following two standalone checks use public test data. The first requires
Python's ``cryptography`` package and reproduces BPSec integrity and
authenticated encryption (BIB/BCB) contexts. The second requires a release
build of ARDORA and verifies mutually authenticated
TLS 1.3 between adjacent TCPCL peers:

.. code-block:: sh

   python3 doc/project/evidence/protocol/bpv7/verify_bpsec_contexts.py --aes
   python3 doc/project/evidence/model/dtn/verify_tcpcl_tls.py --mode release

Neither check alters the UDP waypoint experiment above, but comparing them
clarifies the architectural boundary. Sketch one TLS 1.3 connection from the sensor to a relay. The relay stores the
bundle, then opens a second connection to shore. What can shore prove about
the original sensor from its own TLS session with the relay? Only that the *relay* authenticated the second leg—not
that the payload survived storage unmodified. End-to-end provenance requires
BPSec.
