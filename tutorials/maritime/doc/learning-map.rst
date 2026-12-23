Learning paths, model choices and glossary
==========================================

Choose a track if you are planning a sequence of experiments. If you
already have a question, go straight to the model table. For example,
to explain a late reading, first decide whether you need to measure
the travel time through water or the wait for a connection to shore.
Those questions call for different models.

.. contents:: On this page
   :local:
   :depth: 2

---

Where would you like to start?
------------------------------

.. figure:: learning-tracks.svg
   :width: 100%
   :align: center
   :alt: Four reading paths for networking, underwater acoustics, autonomous vehicles and maritime radio.

   Four reading paths spanning physical channels, MAC/routing,
   AUV localization, coastal VDES/LEO constellations, and BPv7 DTN.

Pick the track that matches your goal. To run a fleet without a GUI,
start with :ref:`lost bids in Cmdenv <maritime-fleet-cmdenv>`.

1. Follow one reading to shore
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Start with :doc:`/doc/src/users-guide/at-sea`. Build a seabed-to-shore network step by step in
   :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`.
2. Experiment with live underwater path loss, noise, and DBR timers in
   :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`.
3. Compare a single link with multiple transmitters in
   :doc:`Acoustic Link </showcases/acoustic/doc/index>` and
   :doc:`Acoustic Network </showcases/acousticnetwork/doc/index>`.
4. Explore coastal marine gateways and freshness policies in
   :doc:`Maritime Gateway </showcases/maritimegateway/doc/index>` and
   :doc:`Gateway Freshness </showcases/maritimegateway/freshness/doc/index>`.
5. Inspect store-and-forward delivery in
   :doc:`DTN Collection </showcases/dtncollection/doc/index>`.
6. See all tiers working together in the
   :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`.
7. Work through structured 60-minute assignments in
   :doc:`Classroom & Self-Study Maritime Labs </tutorials/maritime/doc/labs>`.

2. Share an underwater channel
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Begin with :doc:`/doc/src/users-guide/reception`. A weak signal and a
busy channel can both leave the sink empty. First predict what reaches
one receiver, then add a second transmitter and ask who should wait.

1. Compare analytical absorption and noise with ray tracing in
   :doc:`Acoustic Channels </showcases/acousticchannels/doc/index>` and
   :doc:`BELLHOP Replay </showcases/underwater/bellhop/doc/index>`.
2. Evaluate modem presets, energy accounting, and reception models in
   :doc:`Acoustic Modems </showcases/acousticmodems/doc/index>`,
   :doc:`Acoustic Energy </showcases/acousticenergy/doc/index>`, and
   :doc:`Underwater Reception </showcases/underwater/reception/doc/index>`.
3. Study contention and reservation MACs (ALOHA, T-Lohi, Slotted FAMA) in
   :doc:`Slotted FAMA </showcases/acousticfama/doc/index>` and
   :doc:`Underwater Scheduling </showcases/underwater/scheduling/doc/index>`.
4. Predict :doc:`when a second relay cancels </doc/src/users-guide/relay-timing>`.
   Compare flooding, depth and position rules in
   :doc:`Underwater Routing </showcases/underwaterrouting/doc/index>`.
5. Explore hybrid short-range blue-green optical links in
   :doc:`Underwater Optical </showcases/underwateroptical/doc/index>`.

3. Guide a moving underwater vehicle
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

An autonomous underwater vehicle (AUV) can follow a route even when
there is no link to its operator. Keep two tracks as you work. Where
is the vehicle, and where does its navigation system think it is?

1. Model 3D AUV trajectories and moving acoustic channels in
   :doc:`Underwater Mobility </showcases/underwatermobility/doc/index>` and
   :doc:`Mobile Acoustic Replay </showcases/acousticmobilereplay/doc/index>`.
2. Run acoustic ranging, live 3D localization, and dead-reckoning fusion in
   :doc:`Underwater Ranging </showcases/underwaterranging/doc/index>`.
3. Compare four pairs of runs in the :doc:`autonomous survey <autonomous-survey>`.
   Measure position error, missed waypoints, task assignments and remaining energy.
4. Visualize live 3D AUV missions, acoustic wavefronts, optical cones, and DTN
   bundle transfers in
   :doc:`Ocean Survey in OpenSceneGraph </showcases/maritime-osg-underwater/doc/index>`.
5. Bridge underwater JANUS frames into IP/DTN shore pipelines in
   :doc:`JANUS Gateway </showcases/maritimegatewayjanus/doc/index>`.
6. Combine ocean-current drift, sound-speed profiles, and optical offload in
   :doc:`AUV Data-Mule Swarm, Ocean Currents & SSP </showcases/maritimeswarm/doc/index>`.

4. Reach ships from shore and space
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

First try :doc:`/doc/src/users-guide/reception`. Then read
:doc:`/doc/src/users-guide/ch-ais` and :doc:`/doc/src/users-guide/ch-vdes`.
How does the wait for a free slot differ from the wait for a satellite
to rise above the horizon?

1. Review coastal radio propagation in
   :doc:`Maritime Propagation </showcases/wireless/maritimepropagation/doc/index>`.
2. Explore VHF Data Exchange System (AIS, ASM, VDE-TER, VDE-SAT) in
   :doc:`VDES Overview </showcases/vdes/index>`,
   :doc:`VDE-TER Terrestrial </showcases/vdes/terrestrial/doc/index>`,
   :doc:`ASM Offloading </showcases/vdes/asmoffloading/doc/index>`, and
   :doc:`Spectrum Sharing </showcases/vdes/sharing/doc/index>`.
3. Evaluate single-satellite and multi-satellite LEO pass handovers in
   :doc:`VDE-SAT Satellite </showcases/vdes/satellite/doc/index>` and
   :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`.
4. Combine multi-bearer gateways (UDP, VDE-TER, VDE-SAT, BPv7 DTN) in
   :doc:`Adaptive Maritime Gateway </showcases/maritimegatewayvde/adaptive/doc/index>`,
   :doc:`DTN TCPCLv4 </showcases/dtncollection/tcpcl/doc/index>`, and
   :doc:`BPSec Protection </showcases/dtncollection/protection/doc/index>`.
5. Visualize coastal vessels, AIS/VDE-TER links, and LEO satellite sky arcs in
   :doc:`North Light in OpenSceneGraph </showcases/maritime-osg-vdes/doc/index>`.

---

Which Model Should I Pick? (Decision Matrix)
--------------------------------------------

Underwater Channels & Physical Layer
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 24 28 24 24

   * - Model
     - Physics / Fidelity
     - Best For
     - Trade-Offs
   * - :ned:`AcousticPathLoss` + :ned:`AcousticBackgroundNoise`
     - Analytical Thorp absorption, geometric spreading (:math:`k`), and Wenz ambient noise (1–50 kHz).
     - Fast parameter sweeps, protocol design, teaching, and unit tests.
     - Pair with :ned:`AcousticSspPropagation` for a depth profile or a single reflected path. The default direct path omits echoes.
   * - :doc:`BELLHOP replay </showcases/underwater/bellhop/doc/index>`
     - Offline ray-traced arrivals (eigenrays, delay spread, bathymetry) replayed from external datasets.
     - Studying a particular geometry and sound-speed profile.
     - Requires pre-computed BELLHOP tables for the scenario geometry.
   * - :ned:`OpticalPathLoss` (:ned:`OpticalInterface`)
     - 3D directional cone geometry (``beamHalfAngle``, ``fieldOfViewHalfAngle``) + Beer-Lambert exponential extinction.
     - Short transfers during a close approach to a dock or sensor.
     - Requires line-of-sight alignment and degrades rapidly in turbid coastal water.

Underwater MAC Protocols
~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 24 26 26 24

   * - MAC or interface
     - Channel Access Mechanism
     - Best For
     - Watch Out For
   * - `AckingMac <https://inet.omnetpp.org/docs/4.7/api/types/inet.linklayer.acking.AckingMac.html>`__ (default in :ned:`AcousticInterface`)
     - Unscheduled transmit-immediately (no contention resolution).
     - Point-to-point links, PHY/routing isolation, and tutorials.
     - No collision avoidance when multiple transmitters share a channel.
   * - :ned:`AcousticCsmaInterface`
     - Listen before transmitting.
     - Testing whether deferring during a busy period helps.
     - A signal in flight can arrive after the check.
   * - :ned:`AcousticTdmaInterface`
     - Assign a different time slot to each sender.
     - Regular sampling with a shared clock.
     - Allow for propagation and clock error between slots.
   * - :ned:`AcousticSlottedAlohaMac`
     - Time-slotted random access with backoff.
     - Lightly loaded sensor fields and simple multi-node baselines.
     - Throughput saturates quickly under hidden terminals and long propagation delays.
   * - :ned:`AcousticToneAccessMac` (T-Lohi)
     - Tone-based contention rounds with orthogonal frequency pilot contender counting.
     - Contested underwater channels and multi-hop broadcast/multicast routing.
     - Adds contention-round overhead proportional to max propagation delay.
   * - :ned:`AcousticFamaMac` (Slotted FAMA)
     - Slotted RTS/CTS floor acquisition with broadcast support.
     - Moderate-to-heavy traffic with hidden terminals and multi-hop underwater forwarding.
     - Slot length scales with propagation delay; inefficient for tiny payloads.

Underwater Multi-Hop Routing
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 26 26 26

   * - Protocol
     - Forwarding Criterion
     - Required Node Knowledge
     - Strengths / Limits
   * - :ned:`UnderwaterFlooding`
     - Duplicate-suppressed broadcast flood.
     - Packet identity and recent forwarding history.
     - Reaches beyond a single candidate route. Extra copies can collide.
   * - :ned:`UnderwaterDbr` (DBR)
     - The larger the upward progress, the shorter the holding time.
     - Own depth and the previous sender's advertised depth.
     - A path requiring a deeper hop can stall.
   * - :ned:`UnderwaterVbf` (VBF)
     - Virtual routing pipe from source to sink using a desirableness factor.
     - 3D node position (ground truth or live :ned:`RuntimePositionAdapter` estimate).
     - A narrow pipe excludes more relays and may leave a gap.
   * - :ned:`UnderwaterHhVbf` (HH-VBF)
     - Hop-by-hop virtual pipe re-anchored at each forwarder.
     - 3D node position (ground truth or live estimate).
     - Can include a relay outside the original pipe. A gap may still stop forwarding.

Surface & Shore Backhaul Bearers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 24 26 26 24

   * - Backhaul Option
     - What sets the delay?
     - Best For
     - Key modules
   * - Wired Ethernet / Direct UDP
     - Cable length, line rate and queueing.
     - Cabled observatories and baseline gateway testing.
     - :ned:`MarineObservationGateway`, `EthernetLink <https://inet.omnetpp.org/docs/4.7/api/types/inet.node.ethernet.EthernetLink.html>`__
   * - Coastal VDE-TER (VHF)
     - Shore coverage, grant timing and transfer size.
     - Near-shore buoys, vessels, and AIS/ASM offloading.
     - :ned:`VdesVessel`, :ned:`VdeTerMac`, :ned:`MarineMultiBearerGateway`
   * - LEO VDE-SAT Constellation
     - Pass geometry, bulletin reception and allocated slots.
     - Open-ocean buoys and vessels beyond VHF horizon.
     - :ned:`VdeSatMac`, :ned:`VdesOsgVisualizer`
   * - BPv7 DTN Store-and-Forward
     - Contact order, available storage, transfer time and expiry.
     - Surviving intermittent contacts with local storage and optional BPSec.
     - :ned:`BundleProtocolAgent`, :ned:`BundleUdpCla`, :ned:`BundleTcpCla`, :ned:`MarineDtnMultiBearerGateway`

---

Maritime Glossary & Units Reference
-----------------------------------

Acronyms & Protocols
~~~~~~~~~~~~~~~~~~~~

.. glossary::

   AIS
      Automatic Identification System — maritime VHF broadcast system for vessel
      position, identity (MMSI), and safety messages.

   AoI
      Age of Information — current time minus the greatest creation time
      among observations received from this source. An older sample arriving
      late leaves the age unchanged at that instant.

   ASM
      Application-Specific Messages — maritime VHF messaging offloaded onto
      VDES channels to relieve AIS congestion.

   AUV
      Autonomous underwater vehicle. It can follow a survey route and
      make decisions onboard while out of contact with the operator.

   Bearer
      A way to carry the data over part of the route, such as a
      directed optical link or a satellite service.

   Bathymetry
      The depths and shape of the seabed. Subtract the vehicle's depth
      from the local bottom depth to obtain its vertical clearance.

   BELLHOP
      Gaussian beam acoustic ray-tracing model used offline to generate
      site-specific underwater arrival tables replayed by ARDORA.

   BPv7 / BPSec
      Bundle Protocol version 7 (RFC 9171) and Bundle Protocol Security
      (RFC 9172) for delay-tolerant store-and-forward networking and
      integrity/confidentiality blocks.

   DBR
      Depth-Based Routing — greedy underwater forwarding where shallower nodes
      use shorter holding timers to suppress deeper redundant forwarders.

   Elevation
      Angle above the observer's local horizon. A satellite at 10°
      elevation appears low in the sky even if it orbits hundreds of
      kilometres above Earth.

   Hydrophone
      An underwater microphone that senses sound pressure.

   Knot
      One nautical mile per hour. A nautical mile is 1,852 m, so a
      vessel travelling at 10 knots covers about 5.14 m each second.

   Link margin
      Difference in decibels between a predicted or measured level
      and a requirement. A margin of 3 dB allows about a factor of
      two reduction in received power before reaching the limit.

   Mooring
      Equipment that holds a buoy or instrument near a chosen location.
      Currents can still move a tethered instrument.

   Slant range
      Straight-line separation in three dimensions. It includes the
      difference in height or depth.

   JANUS
      NATO STANAG 4748 standard digital underwater acoustic coding format for
      interoperable baseline discovery and short telemetry.

   MMSI
      Maritime Mobile Service Identity — 9-digit vessel or shore station
      identifier used in AIS and VDES addressing (e.g., ``244000001``).

   SNIR
      Signal-to-noise-and-interference ratio. Divide wanted power by
      the sum of noise and interference powers in the receiving band.
      Check whether a model uses a minimum or an average across the
      packet and its spectrum.

   Slotted FAMA
      Slotted Floor Acquisition Multiple Access — RTS/CTS reservation MAC
      synchronized to slots longer than the maximum propagation delay.

   T-Lohi
      Tone-Lohi — energy-efficient underwater reservation MAC using short
      wake-up / contention tones (and orthogonal pilot frequencies in ARDORA)
      before data transmission.

   TCPCLv4
      TCP Convergence-Layer Protocol version 4 (RFC 9174) for reliable BPv7
      bundle transfer over TCP with residence-time expiry.

   VBF / HH-VBF
      Vector-Based Forwarding / Hop-by-Hop VBF — 3D geographic underwater
      routing along a virtual cylindrical pipe toward the sink.

   VDES (VDE-TER / VDE-SAT)
      VHF Data Exchange System — ITU-R M.2092 maritime radio standard uniting
      AIS, ASM, terrestrial VHF data (VDE-TER), and LEO satellite data
      (VDE-SAT).

Units & Coordinate Conventions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- **Simulation time.** With ``simtime-resolution = ns``, one tick is a
  nanosecond. A 25 m flight at 1,500 m/s lasts 16,666,666.67 ticks.
  Expect rounding when comparing a trace with a hand calculation.
- **Depth and height.** In an upward-pointing local frame, depth is
  ``surfaceZ`` minus the node's z coordinate. With the surface at zero,
  z = −15 m means 15 m deep. A negative coordinate alone says nothing
  about depth until you know the surface reference.
- **Global coordinates (WGS84 / ECEF):** :ned:`VdesOsgVisualizer` and LEO
  :ned:`VdeSatMac` constellation scenarios map geographic latitude/longitude and
  orbital altitude onto Earth-centered coordinates for accurate elevation-angle
  and pass-handover geometry.
- **Power vs. spectral density** (``dBm`` vs. ``dBmWpMHz``): Narrowband
  receiver sensitivity and TX power are specified in ``dBm`` or ``W``
  (e.g., ``defaultSensitivity = -130dBm``), while wideband noise spectral
  density uses power per unit frequency (``WpHz`` / ``dBmWpMHz``). In
  :ned:`AcousticBackgroundNoise`, Stojanovic/Wenz ambient noise levels in
  dB re 1 µPa²/Hz are converted to ``WpHz`` via the seawater acoustic impedance
  reference :math:`P_{\text{ref}} = 10^{-12} / (1025 \times 1500)\text{ W/Hz}`.
- **Optical extinction coefficient** (``per_m``): Beer-Lambert attenuation
  :math:`e^{-c d}` uses ``extinctionCoefficient`` :math:`c` in m⁻¹
  (typical values: ~0.05 /m in pure open-ocean water, ~0.10–0.15 /m in clear
  ocean, ~0.30–0.50 /m in coastal water, >1.0 /m in turbid harbor water).
