VHF data exchange (VDES)
========================

Can a ship keep reporting its position while it uploads data to a
satellite? Start by identifying which services need the ship's radio
at the same time. ARDORA models four services of the VHF Data Exchange
System (VDES, ITU-R M.2092) on a shared radio medium.

* **Automatic Identification System (AIS)** broadcasts identity and
  position reports.
* **Application-Specific Messages (ASM)** carry short binary messages
  on dedicated channels, including messages for vessels in a geographic area.
* **Terrestrial VHF Data Exchange (VDE-TER)** carries scheduled two-way
  traffic between ships and shore or between peers beyond shore coverage.
* **Satellite VHF Data Exchange (VDE-SAT)** connects ships to low-Earth-orbit
  satellites during a pass.

Use :ned:`VdesVessel` for direct-UTC ships and
:ned:`VdesShoreStation` for coastal stations, assigning each station a unique
Maritime Mobile Service Identity (MMSI), a mobility module, and a common UTC
epoch. Connect them through a :ned:`VdesRadioMedium` anchored to a geographic
coordinate system. Because VDES is backward-compatible, legacy AIS stations can
operate directly on the same medium.

.. figure:: maritime/vdes-harbor-scenario.svg
   :width: 100%
   :align: center
   :alt: Coastal and offshore VDES scenario showing a coastal VdesVessel inside a VdesShoreStation VDE-TER bulletin zone, an offshore VdesVessel using autonomous VDE-TER and VDE-SAT Pair A, and a passing LEO VdesSatellite within 3,000 km slant range.

   Running scenario for this chapter: coastal and open-ocean vessels sharing
   one VHF front end across AIS, ASM, coastal VDE-TER bulletins, and passing
   LEO VDE-SAT satellites.

**How this chapter is organized.** Begin with the service-comparison table to
select the right VDES tier for your traffic. The chapter then walks down the
priority ladder—first **ASM** offloading and single-radio equipment admission,
next coastal **VDE-TER** bulletin zones and rate-adaptation feedback, and
finally beyond-horizon **VDE-SAT** geometry, Pair-C sharing, and multi-satellite
LEO pass handovers.

.. figure:: maritime/vdes-architecture.svg
   :width: 100%
   :alt: VDES four-service hierarchy (AIS, ASM, VDE-TER, VDE-SAT), WGS84 satellite slant-range geometry up to 3,000 km, and ship equipment coordinator priority order.

   Architecture of the ARDORA VDES model. Four services share the vessel's RF
   front end under a strict equipment-coordinator priority order
   (AIS > ASM > VDE-TER > VDE-SAT), while VDE-SAT adds 3D WGS84 line-of-sight
   geometry up to a 3,000 km slant range.

To see all three coastal services operating simultaneously in a single 3D Qtenv
scene, open the :doc:`North Light showcase
</showcases/maritime-osg-vdes/doc/index>`. Use :ned:`VdesOsgVisualizer` to distinguish
over-the-air radio reception from application delivery at an addressed station.

Choose the right VDES service
-----------------------------

A single vessel can host all four services concurrently, so pick the one that
matches your coverage, payload size, and acknowledgment needs. All introductory
configurations live in ``examples/vdes``:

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
     - Short messages (1 B up / 23 B down) or SACK-protected data segments
     - Open ocean via LEO pass (≤ 3,000 km slant)
     - ``VdeSatAccess``, ``VdeSatDataTransfer``

Run ``AisAsmOffloading`` and compare the two settings of ``offload`` to see how
moving application traffic onto ASM preserves AIS channel headroom. Start with
``VdeSatAccess`` to verify bulletin acquisition and short exchanges before
scaling up to long segmented satellite transfers.

.. figure:: maritime/vdes.webp
   :width: 95%
   :alt: Three vessels share the coverage of a terrestrial station and a satellite.

   Qtenv view of ``SharedChannelsWithAllocation`` (run 1) in
   ``showcases/vdes``. Ship 1 has a satellite acknowledgment pending while the
   coast station has assigned an overlapping terrestrial resource—illustrating
   why terrestrial and satellite scheduling must be coordinated on shared
   uplink bands.

Application-specific messages (ASM)
-----------------------------------

Use ``AsmSocket`` to transmit ordinary broadcasts, finite or recurring
scheduled broadcasts, addressed messages, or geographical multicasts. On
mobiles, fixed designations follow the scenario's ``fixedSchedule`` parameter;
on shore stations, the same schedule drives fixed traffic and advertises
FATDMA reservation blocks over the air. Whenever a vessel decodes a shore
FATDMA reservation, it excludes those slots from its own autonomous access. As
in AIS, vessels observe the standard one-minute initial listen period before
autonomous ASM transmission.

At the physical layer, the model accounts for the narrower **16 kHz** signal
bandwidth of ASM alongside the **25 kHz** bandwidth of AIS, integrating flat
background noise power over each listening band. Functional ASM reception
uses a configurable SNIR threshold, while PHY modes capture both information
capacity and RF burst duration. Waveform conformance with M.2092-2 Annex 3
§3.7 is outside the profile. Forward error correction (FEC), interleaving,
scrambling (including uncoded modes), and baseband modulation are omitted.
Analog co-site RF hardware effects also remain abstracted.

Because a single ship shares its VHF antenna and front-end electronics across
services, an **equipment coordinator** enforces single-transmission admission:

* Only one local transmission is admitted at a time.
* Known AIS transmit commitments constrain available ASM opportunities.
* If a new AIS opportunity arises while an ASM frame is already in flight, the
  model lets the admitted ASM frame finish, rejects the overlapping AIS
  attempt, and records the conflict.
* Receive attempts that overlap an admitted local transmission follow the
  configured co-site loss policy. The bundled examples use the conservative
  profile and keep these conflict counters visible in performance reports.

The configurations in ``examples/vdes`` cover mixed AIS/ASM operation, paired
AIS Message 8 vs. ASM offloading workloads, and denser harbor traffic.

Terrestrial VDE (VDE-TER)
-------------------------

To activate terrestrial VDE on a station, set ``enableTer = true`` and ensure
all stations share a common ``utcEpochSeconds`` at or after 1 January 2000.

Coastal VDE-TER operates around a **terrestrial bulletin board** periodically
broadcast by shore stations. The bulletin advertises the shore's service area,
announcement channels, and assignable data lanes:

* Inside an active shore service area, ships follow the decoded bulletin map
  and request channel grants from shore.
* Outside any active service area, ships fall back to the **autonomous
  upper-leg map** for peer-to-peer exchanges.
* Throughout a data-band transition, both bulletin receive chains stay active
  so the vessel never loses track of shore advertisements.

When two coastal service areas overlap, a vessel stays locked to its currently
selected shore station. If that shore's bulletin expires while the ship is
still inside the overlap zone, terrestrial data access is suspended until
either a fresh usable bulletin arrives from that shore or the vessel leaves the
overlap and selects another shore. When laying out multi-shore coastlines,
always assign adjacent shore stations **disjoint bulletin frames, announcement
slots, and assignable data lanes** so their control traffic never collides.

Applications interact with VDE-TER through ``VdeSocket``:

* ``VdeSocket::sendShortData()`` sends compact, low-latency short messages.
* ``VdeSocket::sendSegment()`` requests an allocated unsigned data segment.
  Addressed segments carry up to **65,535 application bytes** across multiple
  fragments; broadcast segments fit within one assigned frame of up to
  **3,006 bytes**.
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

In ``VdeTerRateAdaptation``, the ship offers 16,000 bytes to shore while shore
offers 15,000 bytes to the ship. Keeping both payload lengths identical, run
the configuration from ``examples/vdes`` with feedback disabled and enabled:

.. code-block:: sh

   for mode in false true; do
       ardora --release -u Cmdenv -c VdeTerRateAdaptation -r 0 \
           "--**.terMac.adaptiveMode=$mode" --result-dir="results/$mode" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false > "$mode.log"
       grep 'terApp\]' "$mode.log"
   done

The ship submits its 16,000-byte upload at ``35 s``. With feedback disabled,
the complete segment reaches shore around ``54.613 s`` (19.6 s elapsed); with
adaptive mode enabled, it arrives around ``45.013 s`` (10.0 s elapsed)—cutting
transfer time nearly in half. Notice two subtleties when reading the logs: a
decoded link recommendation can only upgrade *future* resource assignments (it
never alters a burst already on the air), and the receiver delivers the
complete segment slightly before the sender receives its final completion
confirmation.

Satellite VDE (VDE-SAT)
-----------------------

For beyond-horizon maritime coverage, deploy :ned:`VdesSatellite` and
:ned:`VdesSatelliteRadioMedium` together with
INET’s `Wgs84EcefGeographicCoordinateSystem <https://inet.omnetpp.org/docs/4.7/api/types/inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem.html>`__. Both station coordinates and
prescribed orbital trajectory samples are expressed in Earth-centered,
Earth-fixed (ECEF) meters. A satellite link is physically feasible only when
two geometric conditions hold simultaneously:

1. Unobstructed line of sight above the WGS84 reference ellipsoid.
2. A 3D slant range of at most :math:`d_{\text{slant}} \le 3{,}000\text{ km}`.

Within that footprint, the medium applies free-space path loss (FSPL) and
one-way speed-of-light propagation delay:

.. math::

   \text{FSPL}_{\text{dB}} = 20\log_{10}\!\left(\frac{4\pi d_{\text{slant}} f}{c}\right), \qquad
   \tau = \frac{d_{\text{slant}}}{c}

Ensure that all vessels and the satellite share the exact same UTC epoch.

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

The ``examples/vdes`` directory includes ``VdeSatAccess`` (short messages),
``VdeSatDataTransfer`` (assigned segmented transfers),
``TerrestrialSatelliteSharing`` (Pair-C shared-band operation),
``IntegratedVdes`` (all four services running together alongside a matched
control with VDE application traffic disabled), and ``VdesScalability`` (fleet
size sweeps plus a bounded stop/restart case).

Multi-satellite LEO constellations and pass handovers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In a multi-satellite LEO constellation, each :ned:`VdesSatellite` advertises a
bulletin tagged with a distinct ``satelliteId``. When an active pass ends and
its bulletin expires, each vessel's :ned:`VdeSatMac` adopts the next rising
satellite's bulletin, emitting ``satelliteHandover`` and recording
``activeSatelliteId:vector`` and ``satelliteHandovers:last``.

.. figure:: maritime/vdes-ter-sat-handover.svg
   :width: 100%
   :align: center
   :alt: Left panel shows VDE-TER coastal bulletin zones, overlap lock, autonomous fallback, and 16 kB rate-adaptation speedup from 19.6 s to 10.0 s. Right panel shows a multi-satellite VDE-SAT LEO pass handover and Pair A vs. Pair C rules.

   Coastal VDE-TER coverage regimes and rate adaptation (left) alongside
   beyond-horizon VDE-SAT LEO pass handovers and shared-uplink rules (right).

.. tip:: Building Custom LEO Pass Schedules

   See :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`
   for a runnable two-satellite handover with 3D :ned:`VdesOsgVisualizer` sky arcs
   and a BPv7 DTN ground relay. Use ``showcases/vdes/constellation/generate_leo_pass.py``
   (or Section 4 of the :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`)
   to compute circular-orbit Keplerian ECEF trajectories and matching
   :ned:`VdeSatMac` / :ned:`BundleUdpCla` contact schedules from altitude,
   inclination, satellite count, and minimum elevation angle.

Explore the :doc:`VDES showcases
</showcases/vdes/index>`, which present measured comparisons for ASM
offloading, terrestrial bulletin expiry, adaptive rate control, satellite
visibility windows, and shared-channel admission. As with terrestrial VDE, the
satellite model uses functional packet-level reception thresholds. It measures
timing, resource allocation and interference interactions within the modeled
scenario. The spreading-code receiver capability to detect overlapping
satellite bulletin waveforms recommended in M.2092-2 Annex 5 §2.5.2 and
Annex 6 §5 is outside this profile. A decoded bulletin represents a successful
packet reception. Absolute propagation loss, receiver error curves, and
partial-band interference require external calibration for quantitative
field prediction.

Continue with :doc:`ch-acoustic` to move below the waterline into underwater
acoustic and optical links, or jump to :doc:`ch-observations` to feed seabed
readings into a coastal VDE-TER / VDE-SAT gateway.
