How a ship discovers a satellite and receives a page
====================================================

A ship has a report for a satellite. The satellite also has a
message for the ship. How do the two stations find each other
when the ship is beyond coastal coverage?

In satellite VHF Data Exchange (VDE-SAT, ITU-R M.2092) the two
directions begin on **pair A**. A bulletin tells a ship how to
request service. A page tells an individual ship that downlink
data are waiting. Follow the two signals in ARDORA, then place
Earth between the fleet and the satellite.

In this showcase, three vessels listen for the satellite bulletin on pair A. In
run 0, the prescribed low-Earth-orbit (LEO) satellite track has unobstructed
line of sight to the fleet; in run 1, the track is placed on the opposite side
of the Earth. Both runs submit the exact same 1,500-byte uplink from ship 0 and
2,200-byte downlink to ship 1, revealing how orbital visibility governs both
delivery and failure behavior.

.. figure:: exchange.svg
   :width: 100%
   :alt: Satellite to Ship 0, Bulletin on pair A. Ship 0 to Satellite, 1,500-byte upload. Satellite to Ship 1, 2,200-byte download.

   Read each arrow in its own direction. Ship 2 also listens for the bulletin.
   The two data segments belong to independent applications.

.. video:: satellite-packets.mp4
   :width: 100%
   :align: center

``SatelliteTransfer``, run 0. The first uplink data burst starts at 94.4 s.
Compare the wait for access with the spacing of the data bursts.
Intermediate fragments are omitted.

:ned:`VdesSatelliteTrajectory` supplies the satellite’s position.
:ned:`VdesSatelliteRadioMedium` determines which signals reach the radio on
:ned:`VdesVessel`. Before looking for the data, check what the ship’s
:ned:`VdeSatMac` could decode. A missing bulletin can prevent the ship from
asking for a link. A missed page means it never heard that a message was
waiting for it.

Why a blocked path produces two different failures
--------------------------------------------------

Uplink and downlink transfers begin differently, which is why Earth occultation
produces asymmetric failures. On the **uplink**, discovery is a strict
prerequisite: the vessel must first decode the satellite's bulletin to learn
where to send a resource request, receive a grant, and transmit data bursts. On
the **downlink**, the satellite initiates the exchange by paging the target
vessel and waiting for a paging response before transmitting payload bursts.

Radio visibility is determined in three-dimensional WGS84 Earth-centered,
Earth-fixed (ECEF) coordinates. A direct path exists only when the straight
line segment between the ship and the satellite clears the Earth's surface—for
a 600 km satellite altitude, the geometric horizon extends to roughly 3,000 km
of slant range. When the line of sight cuts through the Earth, the ship already
knows at submission time that it holds no valid bulletin and can fail
immediately. The satellite, by contrast, cannot tell whether a vessel is
shadowed or merely silent without attempting to reach it, so it must wait
through its scheduled paging opportunities before declaring a timeout.

**Estimate the waiting time.** Even with an unobstructed overhead pass,
scheduled access dominates total latency. In the visible run, the uplink
application submits at 64 s, yet the first data fragment does not start until
94.400 s—a 30.4 s wait before any payload leaves the radio. Once granted, the
payload transfer itself takes only about 0.55 s to reach complete delivery.

Building a visible pass and a blocked control
---------------------------------------------

Rather than simulating a full orbital propagator, the showcase defines two
prescribed tracks in WGS84 ECEF coordinates (in meters) to isolate geometric
visibility cleanly. Ship 0 sits near x = 6,378,137 m. On the
visible track, the satellite starts directly overhead at
x = 6,978,137 m; on the blocked track, the sign of the
satellite's x coordinate is negated so the satellite passes behind the
Earth. Both tracks advance y by 20 km over 240 s. Note that the Qtenv
satellite icon remains in the sky region of the schematic canvas in both runs,
so inspect the trajectory parameter for the physical ECEF coordinates.

Directly overhead, the initial visible slant range is about 600 km. At the
speed of light, one-way radio propagation takes only
:math:`\tau = d / c \approx 600\text{ km} / c \approx 2\text{ ms}`—three
orders of magnitude smaller than the multi-second intervals between protocol
events below.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 94-100

Read the application logs in both directions
--------------------------------------------

At the start of the visible pass, the satellite broadcasts its bulletin in
fragments so listening ships can acquire the access schedule. On the uplink,
follow the sequence from ship 0's resource request to the satellite's grant and
the first data burst. At 94.954 s the satellite has reassembled the 1,500-byte segment and delivered
it to its application. Ship 0 learns of the success at about 101.192 s. The
remaining acknowledgment takes roughly 6.24 s.

On the downlink, a separate satellite application submits 2,200 bytes for
ship 1 at 106 s. The satellite pages ship 1, waits for a response confirming
that the vessel is reachable, and then transmits the sequence of data bursts.
When inspecting the logs, always pair each request number with its station
identity, because the ship and the satellite maintain independent request
counters.

In the blocked run, locate the first missing event in each direction. On the
uplink, ship 0 lacks a valid bulletin and never transmits a request; on the
downlink, the satellite still transmits its scheduled pages into the shadow of
the Earth. Although neither transfer delivers data, only the satellite spends
most of the simulation waiting for a response that cannot arrive.

Run the showcase
----------------

From ``showcases/vdes``, run both tracks:

.. code-block:: sh

   ardora --debug -u Cmdenv -c SatelliteTransfer -r 0
   ardora --debug -u Cmdenv -c SatelliteTransfer -r 1

.. figure:: qtenv.webp
   :alt: Qtenv shows the satellite and three vessels in the visible-track run.

   The ``SatelliteTransfer`` run 0 setup in Qtenv.

Results
-------

In the visible run, the satellite begins transmitting its first six bulletin
fragments at 59.998 s. Ship 0 requests resources at 76.800 s and the satellite
issues a grant at 81.598 s. The first uplink fragment on Link ID 21 starts at
94.400 s. By 94.954 s the satellite has the entire 1,500-byte segment. For the
downlink, paging starts at 122.398 s, ship 1 responds at 136.800 s, and four
Link ID 25 bursts deliver all 2,200 bytes by 207.192 s, with the final
acknowledgment confirming the transfer at 215.461 s.

In the blocked run, ship 0 holds no usable bulletin when its application
submits the uplink at 64 s and immediately reports no access. On the downlink,
the satellite transmits two pages—at 122.398 s and 160.798 s—and, receiving no
reply, terminates the request with a timeout at 201.469 s. Because the receive
path evaluates ECEF line-of-sight visibility and one-way propagation
independently of local transmit attempts, comparing the RF transmission log
with the application delivery log separates what was sent from what could be
heard.

.. figure:: request-latency.png
   :alt: Both visible transfers deliver, while the blocked uplink fails at submission and the blocked downlink times out after about 95 seconds.

   Elapsed time from submission to delivery and sender outcome for both
   directions. The missing delivery markers in the blocked run represent
   requests that never delivered a complete segment.
   See :ref:`vdes-showcase-figures` for the plot commands.
