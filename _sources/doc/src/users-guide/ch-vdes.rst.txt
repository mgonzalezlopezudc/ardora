VHF Data Exchange System (VDES)
===============================

.. image:: ../chapter-art/users-guide/ch-vdes.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey ship transmits to a passing satellite while a coastal radio station stands within sight.

A ship has permission to upload part of a survey file to a satellite. Its
next position report is due in the same slot. Both frequencies are clear.
On board the ship, there’s just one transmitter.

The **VHF Data Exchange System** (VDES, ITU-R M.2092) has four services
that can share a transmitter. During a satellite pass, how much time does
the ship actually get to send data? Check the channel assignments in
ARDORA, then compare when the file arrives with when the sender learns of
its delivery.

Services on a common transmitter
--------------------------------

* **Automatic Identification System (AIS)** broadcasts identity and
  position reports.
* **Application-Specific Messages (ASM)** carry short binary messages
  on dedicated channels, including messages for vessels in a geographic area.
* **Terrestrial VHF Data Exchange (VDE-TER)** carries scheduled two-way
  traffic between ships and shore or between peers beyond shore coverage.
* **Satellite VHF Data Exchange (VDE-SAT)** connects ships to low-Earth-orbit
  satellites during a pass.

Consider two requests at the same instant. A position report has a
slot on one frequency and a data upload has a grant on another. A
receiver tuned to either frequency might hear a clear channel. Can
one transmitter send both bursts? This is a conflict **on the ship**.
A collision **at shore** would instead involve signals arriving together
in the same listening band. Look for different evidence in each case.

.. figure:: maritime/vdes-harbor-scenario.svg
   :width: 100%
   :align: center
   :alt: Coastal and offshore VDES scenario showing a coastal VdesVessel inside a VdesShoreStation VDE-TER bulletin zone, an offshore VdesVessel using autonomous VDE-TER and VDE-SAT Pair A, and a passing LEO VdesSatellite within 3,000 km slant range.

   Start with the vessel near the coast. It can hear the shore
   station's schedule. Now move offshore. A ship can still talk to
   a neighbour even when shore has disappeared below the horizon.

.. figure:: maritime/vdes-architecture.svg
   :width: 100%
   :alt: VDES four-service hierarchy (AIS, ASM, VDE-TER, VDE-SAT), WGS84 satellite slant-range geometry up to 3,000 km, and ship equipment coordinator priority order.

   Read the priority order as a guide to planning transmissions.
   Once an admitted burst starts, a later request cannot interrupt it.
   The 3,000 km range limit on the right belongs to this satellite model.

Who may use a channel?
----------------------

Suppose a port broadcasts a notice to vessels inside a harbour.
A ship outside the selected area may still receive enough radio
power to decode the message. **Geographical multicast** uses position
to decide which receivers should act on it. Radio coverage decides
who can hear it in the first place.

Why move a message off AIS? Consider the 100 ships in
:doc:`ch-ais`. Give each ship one extra two-slot AIS broadcast per
minute. Demand rises from 600 to 800 slots. Moving those broadcasts
to ASM returns 200 slot opportunities to AIS. It still costs the
ship time on its transmitter. The number of ASM slots depends on
the selected format.

Suppose a ship has a survey file to upload. Before sending the file,
it needs to learn where to ask for capacity. A **bulletin** is the
shore station's periodically broadcast map of the local service.
A **grant** assigns specific transmission resources to a request.
Hearing the map lets the ship ask. Receiving a grant tells it when
and where it can send.

Geometry and duration of a satellite pass
-----------------------------------------

Stand on deck and picture a satellite passing overhead. At its highest
point the range equals its altitude. As it moves toward the horizon the
range grows even if the altitude stays constant. The same transmitter
power must now illuminate a larger area. Doubling the range costs about
6 dB in free space and doubles the flight time.

How much of a pass can you use?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stand facing the horizon. Rotate your gaze upwards until you see
the satellite. That angle is its **elevation**. Straight overhead
is the **zenith**, at 90°. A minimum elevation, sometimes called an
elevation mask, excludes the low part of the sky where an obstruction
on deck could block the path. Altitude measures height above Earth.
Slant range measures distance from the ship.

.. figure:: maritime/elevation.svg
   :width: 100%
   :alt: At 600 km altitude, a pass through the zenith lasts 510 seconds above 10 degrees and 247 seconds above 30 degrees. The corresponding longest paths are 1,932 and 1,075 km.

   Follow the curve from left to right. At each pair of dots the
   satellite crosses the same elevation on the way up and down.
   The bars measure time above each limit. Range labels apply at
   the dots, where the path is longest for that limit.

Try changing the minimum elevation from 10° to 30° in the
:ref:`orbit calculator <maritime-explorer-vdesat>`. The longest
one-way flight shrinks from about 6.4 to 3.6 ms. In exchange you give
up **263 seconds** of visibility. For an upload that needs five minutes,
the higher mask rules out a continuous transfer even with immediate
access. The lower mask leaves time, provided you can use the service.

The plot assumes a fixed observer on a spherical Earth of radius
6,371 km and a circular orbit directly overhead. A pass to one side
can peak below the mask. Even at zero elevation the 600 km orbit
has a slant range of only about 2,829 km, by Pythagoras on the
tangent to Earth. The model's separate 3,000 km ceiling can matter
for higher orbits.

Where do those 510 seconds come from?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The ship measures an angle above its **local horizon**. The orbit
clock measures an angle around **Earth's centre**. To convert between
them, join the ship, the satellite and Earth's centre in a triangle.

.. figure:: maritime/pass-geometry.svg
   :width: 690px
   :alt: At the ship, the radius is perpendicular to the local horizon. The line of sight makes angle E above that horizon. At Earth's centre the angle between the ship and satellite is phi.

   At the ship, start at the horizon and look up through angle
   :math:`E`. At the centre, start on the radius through the ship
   and turn through angle :math:`\phi`. The drawing exaggerates
   altitude so that you can see both angles.

The angle inside the triangle at the ship is :math:`90^\circ+E`.
That leaves :math:`90^\circ-E-\phi` at the satellite. Apply the
sine rule to the two known sides, Earth's radius :math:`R` and the
orbital radius :math:`R+h`.

.. math::

   \frac{\cos(E+\phi)}{R} = \frac{\cos E}{R+h},
   \qquad
   \phi = \arccos\!\left(\frac{R}{R+h}\cos E\right)-E.

At 600 km altitude and 10° elevation, :math:`\phi` is 15.84°.
An overhead pass sweeps out that angle twice, once on approach
and once on departure. A circular orbit covers equal angles in
equal times. The calculator uses a period of 5,792 s at this
altitude. The ship sees about :math:`2\times15.84/360` of one
orbit, or **510 s**. At 30° elevation, try the same calculation with a central
angle of 7.68°.

If a complete transfer needs five minutes, how long after the
10° crossing can it start? At most 210 s later. Every second spent
waiting for a bulletin or a grant comes out of that allowance.

For slant range :math:`d_{\text{slant}}` in metres and carrier
frequency :math:`f` in hertz, the free-space path loss (FSPL)
and flight time follow from the speed of light :math:`c` in m/s.

.. math::

   \text{FSPL}_{\text{dB}} = 20\log_{10}\!\left(\frac{4\pi d_{\text{slant}} f}{c}\right), \qquad
   \tau = \frac{d_{\text{slant}}}{c}

A satellite can be in view while the transmitter is busy or the
ship is still waiting for a usable bulletin. The geometric window
is an upper bound on the time available to this transfer.

VDES modelling in ARDORA
------------------------

The example separates the propagation path from the equipment
on each ship. Start with one vessel and one coast station. Add
a satellite once you can identify a terrestrial grant in the log.

Use :ned:`VdesVessel` for ships synchronized directly to Coordinated
Universal Time (UTC) and :ned:`VdesShoreStation` for coast stations.
Give each a unique Maritime Mobile Service Identity (MMSI), a mobility
module and the same time origin. Connect them through a geographically
referenced :ned:`VdesRadioMedium`. Legacy AIS stations can share it.

To see all three coastal services operating simultaneously in a single 3D Qtenv
scene, open the :doc:`North Light showcase
</showcases/maritime-osg-vdes/doc/index>`. Use :ned:`VdesOsgVisualizer` to distinguish
over-the-air radio reception from application delivery at an addressed station.

Choosing a configuration
~~~~~~~~~~~~~~~~~~~~~~~~

The examples below combine services on one ship. Start in
``examples/vdes`` for data exchange or ``examples/ais`` for the
position-report baseline. The priorities describe the model's
transmitter planning order. A transmission already in progress
runs to completion.

.. list-table:: Comparing the four VDES services at a glance
   :header-rows: 1
   :widths: 16 20 26 18 20

   * - Service
     - Priority & channel
     - Typical payload & delivery
     - Coverage
     - Starting config
   * - **AIS**
     - Priority 1 (25 kHz)
     - Periodic position reports; optional Message 8 binary broadcasts
     - Coastal / ship-to-ship VHF
     - ``MixedFleet`` (``examples/ais``)
   * - **ASM**
     - Priority 2 (16 kHz)
     - Short binary broadcasts, addressed, or geographical multicasts
     - Coastal / ship-to-ship VHF
     - ``AisAsmOffloading``
   * - **VDE-TER**
     - Priority 3 (coastal lanes)
     - Short data or allocated segments (up to 65,535 B addressed; 3,006 B broadcast)
     - Shore-controlled or autonomous peer VHF
     - ``VdeTerControlled``, ``VdeTerAutonomous``
   * - **VDE-SAT**
     - Priority 4 (Pair A / Pair C)
     - Short messages (1 B up / 23 B down) or data segments with selective acknowledgments for addressed traffic
     - Open ocean via LEO pass (≤ 3,000 km slant)
     - ``VdeSatAccess``, ``VdeSatDataTransfer``

Run ``AisAsmOffloading`` and compare the two settings of ``offload`` to see how
moving application traffic onto ASM preserves AIS channel headroom. Start with
``VdeSatAccess`` to verify bulletin acquisition and short exchanges before
scaling up to long segmented satellite transfers.

.. figure:: maritime/vdes.webp
   :width: 95%
   :alt: Three vessels share the coverage of a terrestrial station and a satellite.

   In ``SharedChannelsWithAllocation`` (run 1) in ``showcases/vdes``, ship
   1 still owes a satellite acknowledgment when the coast station assigns
   an overlapping terrestrial resource. The two schedules compete for the
   same uplink band.

Moving application traffic from AIS to ASM
------------------------------------------

Use ``AsmSocket`` for a broadcast, an addressed message or a
geographical multicast. A mobile station can follow its configured
``fixedSchedule``. On shore the schedule also advertises fixed access
TDMA blocks. A ship that decodes the reservation excludes those slots
from its own autonomous choices. As in the AIS example, the ship
listens for a minute before starting autonomous access.

Compare the noise powers at the two receivers. The ASM model
integrates a flat noise spectrum over **16 kHz**, the AIS model
over **25 kHz**. At the same noise density the ratio is 16/25,
about 1.94 dB less noise in the ASM band. This calculation alone
cannot predict the success of either packet.

The ASM receiver tests the signal-to-noise-and-interference ratio
(SNIR) against a threshold. The physical layer modes determine
capacity and burst duration. They omit forward error correction,
interleaving, scrambling (including in uncoded modes) and baseband
modulation. Waveform conformance with M.2092-2 Annex 3 §3.7 and
analogue interactions between nearby radios remain outside the model.

.. admonition:: An AIS report falls due during an ASM transmission

   The equipment coordinator considers known AIS commitments when it
   plans ASM transmissions. Suppose a new AIS opportunity arises
   after the ASM burst starts. Only one transmitter can be active.
   The coordinator lets ASM finish and records the overlapping AIS
   attempt as a conflict. For a reception during a local transmission,
   inspect the co-site loss policy. The examples use the conservative
   profile and record receive conflicts separately.

The configurations in ``examples/vdes`` cover mixed AIS/ASM operation, paired
AIS Message 8 vs. ASM offloading workloads, and denser harbor traffic.

Terrestrial VDE (VDE-TER)
-------------------------

In ``examples/vdes``, follow a transfer through four events. Find the
bulletin, the ship's request, the shore grant and the first data burst.
A wait before the first burst can dominate a short transfer even on a
strong link. To use the service, set ``enableTer = true`` and give all
stations the same ``utcEpochSeconds`` at or after 1 January 2000.

* Inside an active shore service area, ships follow the decoded bulletin map
  and request channel grants from shore.
* Outside any active service area, ships use a shared plan for
  peer-to-peer exchanges on the higher-frequency part of the paired
  channels. This is the **autonomous upper-leg map**.
* Throughout a data-band transition, both bulletin receive chains stay active
  so the vessel can keep listening for shore advertisements.

When two coastal service areas overlap, a vessel stays locked to its currently
selected shore station. What if the bulletin expires while the ship is still in the overlap?
Terrestrial data access stops. It resumes when the same shore station sends a
fresh usable bulletin or when the ship leaves the overlap and selects another
station. When laying out multi-shore coastlines,
always assign adjacent shore stations **disjoint bulletin frames, announcement
slots, and assignable data lanes** so their control traffic never collides.

Applications interact with VDE-TER through ``VdeSocket``:

* ``VdeSocket::sendShortData()`` sends compact, low-latency short messages.
* ``VdeSocket::sendSegment()`` requests an allocated unsigned data segment.
  Addressed segments carry up to **65,535 application bytes** across multiple
  fragments; broadcast segments fit within one assigned frame of up to
  **3,006 bytes**.
* ``VdeSocket::sendExpeditedDownlink()`` submits an addressed segment at
  a terrestrial shore station. The allocator considers eligible expedited
  transfers before ordinary queued segments. It preserves arrival order
  among equally eligible requests in each class. This local policy leaves
  active grants and the over-the-air format unchanged. See the
  :doc:`warning recovery example <maritime-services>`.
* A shore-controlled ship-to-ship segment traverses two independent links via
  the shore station: the sending ship receives the completion status of the
  first hop, while shore records the outcome of the relay hop.

Set ``shore.terMac.duplex`` to advertise the two-leg terrestrial resource map,
and enable ``adaptiveMode = true`` on both participating MACs to activate
functional **Link ID 17 and 19** rate switching based on receiver feedback.
Because the radio model uses occupied symbol counts, flat scalar bands, and
functional SNIR thresholds, quantitative absolute error-rate predictions
require externally calibrated link curves.

Measure the effect of rate-adaptation feedback
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

A receiver that decodes a burst with margin can recommend a faster
transmission mode. If the new mode puts more bits in the same airtime,
fewer allocations may be needed. That gain depends on the feedback
arriving while there is still data to schedule. A short transfer
might finish before the first recommendation can help it.

In ``VdeTerRateAdaptation``, the ship offers 16,000 bytes to shore while shore
offers 15,000 bytes to the ship. Keep each direction’s payload fixed. Run
the configuration from ``examples/vdes`` with feedback disabled and enabled:

.. code-block:: sh

   for mode in false true; do
       ardora --release -u Cmdenv -c VdeTerRateAdaptation -r 0 \
           "--**.terMac.adaptiveMode=$mode" --result-dir="results/$mode" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false > "$mode.log"
       grep 'terApp\]' "$mode.log"
   done

The ship submits its 16,000-byte upload at 35 s. With feedback
disabled, shore receives the segment at 54.613 s. With adaptation,
it arrives at 45.013 s. The ship saves **9.6 s** on delivery.
Its total time to confirmation falls by the same amount. The
return message takes an extra 0.480 s in both runs.

Why does the return path matter?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Reverse direction. At 82 s shore submits 15,000 bytes to another
ship. Predict the time saved at the sender from the time saved at
the receiver, then compare the two rows.

.. figure:: maritime/grants.svg
   :width: 100%
   :alt: In the fixed downlink the ship receives after 13.733 seconds and shore gets confirmation at 13.893. With adaptation those delays are 9.733 and 11.493 seconds.

   Both bars start when shore submits the data. The ship has the
   complete segment at the green marker. Shore learns of success
   at the end of the orange interval.

.. admonition:: The four seconds that save only 2.4 seconds

   The data reach the ship **4 s sooner**, yet shore learns of success
   only **2.4 s sooner**. The final acknowledgment needs its own
   transmission opportunity. The return wait grows from 0.160 to
   1.760 s and absorbs 1.6 s of the gain. Compare the paired runs in
   the :doc:`adaptation showcase </showcases/vdes/adaptation/doc/index>`.
   A recommendation can change a future assignment. A burst already
   under way keeps the format it started with.

Satellite access and bulletin acquisition
-----------------------------------------

Use the spherical calculation to estimate how much time might be
available. Now check the simulated trajectory. In the scenario,
:ned:`VdesSatellite` and :ned:`VdesSatelliteRadioMedium` use INET’s
`Wgs84EcefGeographicCoordinateSystem <https://inet.omnetpp.org/docs/4.8/api/types/inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem.html>`__.
Positions are in metres from Earth's centre on axes that rotate
with Earth (Earth-centred, Earth-fixed or ECEF). Give the ship and
satellite the same time origin in UTC. Otherwise the ship may try
to use a schedule for a different part of the pass.

The medium tests the path against the WGS84 reference ellipsoid,
a slightly flattened model of Earth. A ray must clear it, and
the slant range must be at most 3,000 km. The 10° and 30° masks
above are choices for the calculation.

To enable satellite service on a vessel, set ``enableSat = true`` and bind the
application explicitly to its satellite socket. Before transmitting anything,
the vessel must first acquire a complete **satellite bulletin**. Satellite
channels are organized into two pairs:

* **Pair A** carries satellite discovery, paging, short messages, and
  fixed-mode data sessions. Short uplinks carry **1 application byte**; short
  downlinks carry up to **23 bytes**. Addressed segments use selective
  acknowledgments (SACK), whereas broadcast segments are sent without receiver
  acknowledgments.
* **Pair C** (enabled by activating channel sharing on both satellite and
  vessel) adds shared uplink/downlink data capacity whose assignments are
  advertised via Pair-A control messages. Whenever a vessel is inside coastal
  coverage, it checks decoded shore maps and assignments before transmitting on
  the shared uplink band so satellite traffic yields to terrestrial coastal
  grants. Pair A remains the discovery channel, and the ship's equipment
  coordinator enforces the strict priority ladder **AIS > ASM > VDE-TER >
  VDE-SAT**.

Start in ``examples/vdes`` with ``VdeSatAccess`` for short messages. Use
``VdeSatDataTransfer`` to follow a longer message split across assigned
transmissions. In ``TerrestrialSatelliteSharing``, watch what happens when the
two services share the frequency band on Pair C.

``IntegratedVdes`` runs all four services together. Repeat it with VDE
application traffic disabled to see what the other services can send on their
own. Use ``VdesScalability`` to vary the fleet size or to watch a station stop
and restart during a run.

Multi-satellite LEO constellations and pass handovers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Imagine taking a photograph of the sky at 150 s in the
:doc:`constellation experiment </showcases/vdes/constellation/doc/index>`.
A satellite could appear in the picture while the ship has no usable
schedule. The first schedule expired at 120 s. The next becomes active
on the ship at about 182.39 s.

Read ``activeSatelliteId:vector`` at the vessel's :ned:`VdeSatMac`.
A zero means no active bulletin. The sequence 1 → 0 → 2 → 0 records
two acquisitions separated by a gap. The scalar ``satelliteHandovers:last``
counts **both acquisitions**, including the first one. It cannot tell
you the length of the gap or whether an upload reached shore.

.. figure:: maritime/vdes-ter-sat-handover.svg
   :width: 100%
   :align: center
   :alt: Left panel shows VDE-TER coastal bulletin zones, overlap lock, autonomous fallback, and 16 kB rate-adaptation speedup from 19.6 s to 10.0 s. Right panel shows a multi-satellite VDE-SAT LEO pass handover and Pair A vs. Pair C rules.

   Coastal VDE-TER coverage regimes and rate adaptation (left) alongside
   beyond-horizon VDE-SAT LEO pass handovers and shared-uplink rules (right).

**Plan a pass.** Use the :ref:`explorer <maritime-explorer-vdesat>`
to estimate a duration and export one illustrative ground contact.
For sampled satellite positions and bulletin schedules, use
``showcases/vdes/constellation/generate_leo_pass.py``. The script
accounts for orbital inclination and Earth rotation. Check the ship
coordinates and sampling interval before comparing it with the
overhead calculation.

Detecting the start of a bulletin
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose two satellites transmit at the same time. A receiver can
recognize a known pattern at the start of each transmission even
when it cannot recover either message. The two **training sequences**
SS0 and SS1 give the receiver patterns to look for. Comparing the
incoming signal with a copy of each pattern is called correlation.
A peak suggests where the pattern started.

The :doc:`VDES showcases </showcases/vdes/index>` use packet-level
reception thresholds. On :ned:`VdesCoSiteRadio`, the optional
``bulletinCorrelation`` threshold defaults to zero, which turns
the training check off. A positive threshold up to 1 enables it.
For example, ``bulletinCodes = 3`` means that the detector found
both patterns. It tells you neither how many satellites used each
pattern nor how many bulletins the ship decoded. Look for an active
schedule at the MAC before counting a service opportunity.

The check reconstructs the training sequences for Link IDs 25 and
32 using the modelled powers and arrival times. It assumes corrected
carrier frequency and omits the payload waveform, phase and sampled
noise. This limits what the experiment can establish about reception
under ITU-R M.2092-2 Annex 5 §2.5.2 and Annex 6 §5. For field
predictions, the propagation loss, receiver error curves and
partial-band interference model also need independent calibration.

How far could sound travel while a radio signal covers the 600 km
to a satellite overhead? At 1,500 m/s, just **3 m** in the same
2 ms. Continue with :doc:`water-column` and :doc:`ch-acoustic` to
follow a transmission underwater. For the buoy's choice of a
surface link, see :doc:`ch-observations`.
