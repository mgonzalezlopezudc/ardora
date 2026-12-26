What happens when the shore bulletin expires?
=============================================

Two ships stay at their moorings. During the first minute one asks shore
for permission to transmit. Later the other uses a schedule for direct
ship-to-ship traffic. Neither ship has moved out of range. What expired?

In terrestrial VHF Data Exchange (VDE-TER, ITU-R M.2092) a
**bulletin board** describes a set of transmission opportunities.
Each ship keeps its own copy with a limited lifetime. In this
single-station example expiry removes shore control and lets
the vessels use the autonomous plan.

Follow two separate transfers in ARDORA. Ship 0 begins a
60,000-byte upload while the bulletin is active. After expiry
at 60 s, ship 1 sends 1,400 bytes to ship 0 using the autonomous
upper-leg map. Keeping the positions fixed isolates the effect
of expiry on access. The different payloads preclude a direct
comparison of transfer speeds.

.. figure:: exchange.svg
   :width: 100%
   :alt: Shore to Ship 0, Bulletin and grant. Ship 0 to Shore, 60,000 bytes offered. Ship 1 to Ship 0, 1,400 bytes from ship 1.

   Ship 0 starts as a client of the coast station. After the bulletin expires it
   becomes the receiver of a new peer transfer.

.. video:: terrestrial-packets.mp4
   :width: 100%
   :align: center

``TerrestrialCoverage``, run 0. First the shore station grants an upload.
After the bulletin expires, ship 0 grants a peer transfer and acknowledges
the data.

:ned:`VdesShoreStation` broadcasts the bulletin. On each ship :ned:`VdeTerMac`
tracks the validity of the last bulletin it decoded. When :ned:`VdeTrafficApp`
submits a request, check that local timer first. Compare the destination and
the first control burst before looking at transfer time. A ship that still has
a schedule from shore and one whose copy has expired can follow different
procedures at the same location.

A bulletin is a time-limited map
--------------------------------

When multiple vessels share a coast station, a common bulletin board tells each
ship where to request channel resources and which transmissions the shore
station has authorized. The lifecycle follows three steps: a vessel sends a
**request** expressing demand, the coast station replies with a **grant**
assigning specific slots, and the sender transmits its application segment
across as many fragmented radio bursts as required.

Because the bulletin expires at 60 s, its lifetime acts as a hard ceiling on
remaining shore-coordinated service time. When ship 0 submits 60,000 bytes at
35 s, only 25 s remain before expiry. Completing that upload before the
deadline would require a sustained average application goodput of

.. math::

   \frac{60{,}000\text{ B} \times 8\text{ bit/B}}{60\text{ s} - 35\text{ s}} = 19.2\text{ kbit/s}

across the entire interval, including all time spent waiting for grants. A high
instantaneous bit rate during an individual burst cannot by itself guarantee
completion before the map expires.

Once the shore bulletin expires, vessels switch to the autonomous map to
coordinate direct peer exchanges. At 72 s ship 1 submits a 1,400-byte segment
to ship 0. Check the sender and destination alongside the time. This exchange
is between ships, so its successful delivery tells you nothing about the
earlier interrupted upload to shore.

From application segment to radio bursts
----------------------------------------

An application hands VDE-TER a **segment** defined by a destination identity
and a byte length. For an allocated transfer, the MAC requests channel
resources and transmits the segment as a sequence of fragments across multiple
radio bursts. Two distinct milestones matter for every transfer: the receiving
application needs the complete reassembled segment, while the sending
application waits for its service layer to report the final request outcome.
Observing both events is essential because a receiver typically completes
delivery before the sender receives confirmation.

In this coastal topology, ``ship[0]`` has MMSI 244001001 and the shore station
has MMSI 244000001. Ship 1 addresses its autonomous peer transfer to ship 0's
identity, while ship 2 participates in the network without submitting either
application transfer.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 55-68

Why use two different segment sizes?
------------------------------------

A small upload would finish comfortably before the bulletin expires; choosing
60,000 bytes intentionally keeps ship 0's shore-controlled request active
across the 60 s boundary. Between 35 and 60 s the radio log shows grants from
shore and bursts from the ship. The shore application still has no complete
60,000-byte segment when the bulletin expires and the request stops.

For the autonomous transfer, start a fresh stopwatch at 72 s. Without a valid
shore bulletin, ship 1 and ship 0 coordinate directly on the autonomous upper
leg using peer announcements, grants, and data bursts. Ship 0 delivers the
1,400-byte payload at 77.893 s. Ship 1 receives confirmation at 79.173 s. For
about 1.28 s the receiver already has the data while the sender is still
waiting for news.

**Change one thing at a time.** Keep the 60,000-byte segment and extend the
bulletin’s lifetime past 60 s. Study the first transfer on its own. The change
can also affect the procedure the other ship uses at 72 s. Conversely, to
study offered load, restore the one-minute lifetime and reduce only the upload
size, comparing how many bursts are needed to finish before expiry.

Run the showcase
----------------

From ``showcases/vdes``, run the seed set 1 scenario:

.. code-block:: sh

   ardora --debug -u Cmdenv -c TerrestrialCoverage -r 0

.. figure:: qtenv.webp
   :alt: Qtenv shows a coastal station and three vessels.

   The ``TerrestrialCoverage`` run 0 setup in Qtenv.

Results
-------

.. list-table::
   :header-rows: 1

   * - Simulation time (s)
     - Observation
   * - 35.000
     - Ship 0 submits a 60,000-byte segment to shore.
   * - 60.000
     - The shore bulletin expires. Ship 0 reports its request interrupted.
   * - 72.000
     - Ship 1 submits a fresh 1,400-byte segment to ship 0.
   * - 77.893
     - Ship 0 delivers the complete peer segment.
   * - 79.173
     - Ship 1 reports successful completion.

Compare the shore grant and data RF bursts before 60 s against the peer
announcement, grant, and data RF bursts after expiry. In this scenario, the
second exchange uses an application-selected peer destination, while the
interrupted shore upload terminates cleanly when the first bulletin expires.

.. figure:: request-latency.png
   :alt: The shore request is interrupted after 25 seconds. The peer receives the segment after 5.893 seconds and the sender confirms after 7.173 seconds.

   Elapsed time from each application submission to its sender outcome.
   The peer segment is delivered before confirmation. The interrupted
   upload produces no complete segment at shore.
   See :ref:`vdes-showcase-figures` for the plot commands.
