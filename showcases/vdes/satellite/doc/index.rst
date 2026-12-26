How a ship discovers a satellite and receives a page
====================================================

Beyond the coast station’s reach, a ship has a report for a satellite. The
satellite has a message for that very ship. Each needs to know when the
other will be listening. Who speaks first?

In satellite VHF Data Exchange (VDE-SAT, ITU-R M.2092) the two
directions begin on **pair A**. A bulletin tells a ship how to
request service. A page tells an individual ship that downlink
data are waiting. Follow the two signals in ARDORA, then place
Earth between the fleet and the satellite.

Three vessels listen for the bulletin on pair A. In run 0, the prescribed
low-Earth-orbit (LEO) track gives the fleet a clear view of the satellite.
In run 1, the satellite passes on the far side of the Earth. Both runs
offer a 1,500-byte upload from ship 0 and a 2,200-byte download to ship 1.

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

On the **uplink**, the ship needs the bulletin to learn where to request
resources. It then waits for a grant before sending data. On the
**downlink**, the satellite sends a page and waits for the ship’s reply
before sending data.

ARDORA checks whether the line between the ship and satellite clears the
Earth’s surface in WGS84 Earth-centred, Earth-fixed (ECEF) coordinates. At
600 km altitude the geometric horizon is roughly 3,000 km away along that
line. In the blocked run the ship has no valid bulletin and can reject the
request immediately. The satellite cannot tell a ship below the horizon from
a silent one. It waits for the scheduled paging attempts to finish before
reporting a timeout.

**Estimate the waiting time.** In the visible run the application submits
the uplink at 64 s. The first data fragment starts at 94.400 s. Even with
the satellite overhead, the ship waits 30.4 s for access. From the first
fragment to complete delivery takes only about 0.55 s.

Building a visible pass and a blocked control
---------------------------------------------

The two prescribed tracks use WGS84 ECEF coordinates in metres. Ship 0
sits near x = 6,378,137 m. On the visible track, the satellite starts
directly overhead at x = 6,978,137 m. Reversing the sign of its x
coordinate puts it behind the Earth. Both tracks advance y by 20 km over
240 s. These tracks isolate visibility without a full orbit calculation.
Check the trajectory parameter for the physical position. The Qtenv
diagram shows the satellite in the sky in both runs.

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

In the blocked run, ship 0 reports no access as soon as the application
submits the uplink at 64 s. On the downlink, the satellite sends pages at
122.398 s and 160.798 s. Neither gets a reply, so the request times out at
201.469 s. Compare the RF transmission log with the application delivery
log. The receiver checks ECEF visibility and one-way propagation
independently of the sender’s attempts.

.. figure:: request-latency.png
   :alt: Both visible transfers deliver, while the blocked uplink fails at submission and the blocked downlink times out after about 95 seconds.

   Elapsed time from submission to delivery and sender outcome for both
   directions. The missing delivery markers in the blocked run represent
   requests that never delivered a complete segment.
   See :ref:`vdes-showcase-figures` for the plot commands.
