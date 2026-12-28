Learning paths, model choices and glossary
==========================================

.. image:: ../../../doc/src/chapter-art/photorealistic/choose-a-question.svg
   :alt: Choose the path to study. Follow the ship’s radio, the vehicle’s navigation or sound from an instrument to the buoy and then on to shore.

Choose a route through the book by deciding what you want to explain.
A late temperature reading and an underwater vehicle that misses its
target might both depend on how long sound takes to travel. They need
different evidence.

For the temperature, find the sample time and the first receipt at the
buoy. If the reading crossed the water in one second but has yet to
reach shore nine seconds after sampling, inspect the buoy's queue and
next contact. For the vehicle, compare its estimated position with its
actual position at the moment it declared arrival. Even a perfectly
decoded reply describes a journey that took time.

All four paths end with a decision. Use :doc:`model fidelity
</doc/src/users-guide/fidelity>` to choose which details matter,
:doc:`a controlled comparison </doc/src/users-guide/controlled-experiments>`
to test a prediction and :doc:`uncertainty </doc/src/users-guide/uncertainty>`
to decide how far the result travels. Bring your measurements to the
:doc:`final monitoring mission </doc/src/users-guide/monitoring-mission>`.

The four paths below lead from a physical question to an experiment.
Use the model tables to choose which effects to include and the glossary
to check chart conventions, instruments and units.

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

   Choose by the question you need to answer. A lost reading
   calls for different evidence from a vehicle that missed its
   waypoint, even when both depend on the same acoustic channel.

Pick the track that matches your goal. To run a fleet without a GUI,
start with :ref:`lost bids in Cmdenv <maritime-fleet-cmdenv>`.

1. Follow one reading to shore
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Start with :doc:`Chapter 1 </doc/src/users-guide/network-at-sea>`. Work through
   :doc:`Chapter 4 </doc/src/users-guide/ch-maritime>` and extend the network in
   :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`.
2. Experiment with live underwater path loss, noise, and DBR timers in
   :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`.
3. Compare a single link with multiple transmitters in
   :doc:`Acoustic Link </showcases/acoustic/doc/index>` and
   :doc:`Acoustic Network </showcases/acousticnetwork/doc/index>`.
4. Explore coastal marine gateways and freshness policies in
   :doc:`Maritime Gateway </showcases/maritimegateway/doc/index>` and
   :doc:`Gateway Freshness </showcases/maritimegateway/freshness/doc/index>`.
5. Predict :doc:`the wait for a visit </doc/src/users-guide/contacts>`,
   inspect :doc:`DTN collection </showcases/dtncollection/doc/index>`
   and calculate :doc:`time with a fresh reading </doc/src/users-guide/freshness>`.
6. See all tiers working together in the
   :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`.
7. Work through structured 60-minute assignments in
   :doc:`Classroom & Self-Study Maritime Labs </tutorials/maritime/doc/labs>`.

2. Share an underwater channel
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Begin with :doc:`sound in seawater </doc/src/users-guide/water-column>`.
Trace :doc:`two paths from one transmitter </doc/src/users-guide/multipath>`
to explain a second arrival. Then add a second transmitter and ask
who should wait. For a comparison above water, see :doc:`sea reflection
</doc/src/users-guide/reception>`.

1. Compare analytical absorption and noise with ray tracing in
   :doc:`Acoustic Channels </showcases/acousticchannels/doc/index>` and
   :doc:`BELLHOP Replay </showcases/underwater/bellhop/doc/index>`.
2. Evaluate modem presets, energy accounting, and reception models in
   :doc:`Acoustic Modems </showcases/acousticmodems/doc/index>`,
   :doc:`Acoustic Energy </showcases/acousticenergy/doc/index>`, and
   :doc:`Underwater Reception </showcases/underwater/reception/doc/index>`.
3. :doc:`Move the buoy </doc/src/users-guide/sharing>` until two
   readings arrive together. Decide whether to :doc:`assign turns
   </showcases/underwater/scheduling/doc/index>` or :doc:`let sensors
   reserve the channel </showcases/acousticfama/doc/index>`.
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
First :ref:`turn a reply into a distance <ug:underwater:ranging>`.
Then predict :ref:`which beacon to ask next <ug:underwater:guidance>`.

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

Begin with :doc:`the ferry's course </doc/src/users-guide/chart>`.
Predict where the next report should put the ship. Estimate
:doc:`how far the coast station can hear </doc/src/users-guide/horizon>`
and :doc:`choose a radio service </doc/src/users-guide/radio-services>`.
Follow :doc:`a position report </doc/src/users-guide/ch-ais>` into
:doc:`its transmission slot </doc/src/users-guide/ais-access>`. Compare
:doc:`a data transfer </doc/src/users-guide/ch-vdes>` with
:doc:`a satellite pass </doc/src/users-guide/satellite>`.
How does the wait for a free slot differ from the wait for a satellite
to rise above the horizon?

1. :doc:`Raise the coastal antenna </showcases/wireless/maritimepropagation/doc/index>`
   and check how the received power changes. If a ship falls silent,
   :doc:`predict how long its track remains visible </showcases/ais/vesseltracking/doc/index>`.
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

After the four tracks
~~~~~~~~~~~~~~~~~~~~~

To combine several links and choose a service deadline, take the
:doc:`harbour case </doc/src/systems/50>` through the
:doc:`design review </doc/src/systems/59>`. To change how an instrument
uses the channel, follow :doc:`one packet </doc/src/development/61>`
and :doc:`build an access rule </doc/src/development/64>`. Keep the
:doc:`glossary </doc/src/appendices/a>` open for maritime terms.

---

Which model answers my question?
---------------------------------

Choose models by the mechanism in the question, and add detail when that
mechanism needs it. For example, an isolated link budget predicts power but
cannot represent a competing transmission. A collision model needs both
senders and a receiver model. Validate the selected assumptions for the
ranges, environments and traffic you intend to study.

Suppose an instrument falls silent as a ship sails away. Start with
the simplest model that can explain the change. Path loss can explain
a loss of coverage. It cannot tell you whether another ship used the
same slot. For that you also need the competing transmitter and a
model of how the receiver handles overlapping signals.

Underwater propagation and reception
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

Sharing an acoustic channel
~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 24 26 26 24

   * - MAC or interface
     - Channel Access Mechanism
     - Best For
     - Watch Out For
   * - `AckingMac <https://inet.omnetpp.org/docs/4.8/api/types/inet.linklayer.acking.AckingMac.html>`__ (default in :ned:`AcousticInterface`)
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

Forwarding through underwater relays
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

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

From the surface to shore
~~~~~~~~~~~~~~~~~~~~~~~~~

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
     - :ned:`MarineObservationGateway`, `EthernetLink <https://inet.omnetpp.org/docs/4.8/api/types/inet.node.ethernet.EthernetLink.html>`__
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

Maritime glossary and units
----------------------------

Terms used in the experiments
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. glossary::

   AIS
      Automatic Identification System — maritime VHF broadcast system for vessel
      position, identity (MMSI), and safety messages.

   Anchor
      In acoustic ranging, a beacon whose position is known. A vehicle
      estimates its distance to the beacon from the travel time of sound.

   AoI
      Age of Information — current time minus the greatest creation time
      among observations received from this source. An older sample arriving
      late leaves the age unchanged at that instant.

   ASM
      Application-specific messages. For example, a ship can use a
      separate VDES channel to broadcast harbour information, leaving
      more AIS slots for position reports.

   AUV
      Autonomous underwater vehicle. It can follow a survey route and
      make decisions onboard while out of contact with the operator.

   Bathymetry
      The depths and shape of the seabed. Subtract the vehicle's depth
      from the local bottom depth to obtain its vertical clearance.

   Bearer
      A way to carry the data over part of the route, such as a
      directed optical link or a satellite service.

   Bearing
      Direction from one position to another. A true bearing of 090°
      places the other station due east. A relative bearing measures
      from the bow of the observing vessel.

   BELLHOP
      An acoustic ray tracer. Run it before the simulation to find
      the paths sound takes through water. ARDORA can replay the
      resulting arrival times and gains.

   Berth
      A place for one vessel or vehicle at a dock. In the charging
      studies a reservation holds the berth. A separate message gives
      the vehicle permission to draw power.

   Bow
      The front of a vessel. Its direction is the heading. A current
      can carry the vessel in a different direction.

   BPv7 / BPSec
      Bundle Protocol version 7 (RFC 9171) defines how stations exchange
      bundles. Bundle Protocol Security (RFC 9172) adds blocks that
      let the receiver check or decrypt selected parts of a bundle.

   Bulletin board
      A schedule broadcast by a coast station or satellite. It tells a
      ship when and where it can ask for service. The ship must first
      decode the bulletin and check that its copy is still valid.

   Bundle
      A unit of data that a station can store between contacts. A
      relay can receive it from a sensor, carry it for several minutes
      and send it to shore when the next link opens.

   Buoy
      A floating station. In the observatory examples its underwater
      modem receives the measurement and a separate link takes the
      reading to shore.

   Coast station
      A radio station on land that communicates with ships. A shore
      application may be on a different computer, another hop away.

   Contact
      An interval when a sender has an opportunity to transfer data to
      a peer. A visit can end before the queue is empty.

   Course over ground (COG)
      Direction of travel relative to Earth, measured clockwise from
      true north. A current can carry a ship sideways. See the
      :doc:`ferry example </doc/src/users-guide/chart>`.

   DBR
      Depth-based routing. A relay closer to the surface can forward
      the packet. A relay that makes more upward progress waits less
      time, giving other relays a chance to hear it and cancel.

   Dead reckoning
      Advancing a previous position using estimated motion. Errors in
      speed or direction accumulate until another measurement corrects them.

   Effective Earth radius
      Radius used to draw a bent radio path as a straight line over
      a surface with different curvature. See the :doc:`radio horizon
      </doc/src/users-guide/horizon>` calculation.

   Elevation
      Angle above the observer's local horizon. A satellite at 10°
      elevation appears low in the sky even if it orbits hundreds of
      kilometres above Earth.

   Fix
      A position estimate for a particular time. Joining successive
      fixes gives a track.

   Footprint
      The area on Earth that a satellite can see. Two ships too far
      apart to hear one another can both reach a receiver in orbit
      and interfere there.

   First Fresnel zone
      Region around the direct path where a detour via any point
      inside adds less than half a wavelength to the path length.
      The sea can enter this region even when the antennas can see
      one another.

   Guard time
      Time left free between transmissions. A long journey can let
      one signal spill into the next at the receiver. Try the
      :doc:`two-sensor timeline </doc/src/users-guide/sharing>`.

   Heading
      Direction in which the bow points. A ship tied to a quay has a
      heading even when its speed over ground is zero.

   Hydrophone
      An underwater microphone that senses sound pressure.

   JANUS
      NATO STANAG 4748 standard digital underwater acoustic coding format for
      interoperable baseline discovery and short telemetry.

   Knot
      One nautical mile per hour. A nautical mile is 1,852 m, so a
      vessel travelling at 10 knots covers about 5.14 m each second.

   Link margin
      Difference in decibels between a predicted or measured level
      and a requirement. A margin of 3 dB allows about a factor of
      two reduction in received power before reaching the limit.

   Low Earth orbit (LEO)
      The satellite orbits close enough to Earth that a ship sees it
      cross the sky during a short pass. Successive passes can involve
      different satellites.

   MMSI
      Maritime Mobile Service Identity — 9-digit vessel or shore station
      identifier used in AIS and VDES addressing (e.g., ``244000001``).

   Mooring
      Equipment that holds a buoy or instrument near a chosen location.
      Currents can still move a tethered instrument.

   Pass
      The time a satellite moves through view of a station. The
      usable part can be shorter if the ship is still waiting for the
      transmission schedule.

   Radio horizon
      Greatest separation at which a direct ray can just clear
      Earth's surface for the chosen antenna heights and atmospheric
      model. Actual reception also depends on power, diffraction,
      noise and other signals.

   Range
      The distance between two devices. A vehicle can estimate a range
      from a round trip by removing the time the beacon spent waiting
      to reply, then halving the remaining travel time and multiplying
      by sound speed. This assumes equal outward and return times.

   Slant range
      Straight-line separation in three dimensions. It includes the
      difference in height or depth.

   Slotted FAMA
      Slotted Floor Acquisition Multiple Access — RTS/CTS reservation MAC
      synchronized to slots longer than the maximum propagation delay.

   SNIR
      Signal-to-noise-and-interference ratio. Divide wanted power by
      the sum of noise and interference powers in the receiving band.
      Check whether a model uses a minimum or an average across the
      packet and its spectrum.

   Sound speed profile (SSP)
      How the speed of sound changes with depth. A change in speed
      can bend a sound path and alter the time of arrival.

   Speed over ground (SOG)
      How fast the ship moves relative to Earth. A ship drifting with
      the tide can have zero speed through water and a positive SOG.

   T-Lohi
      Tone-Lohi — energy-efficient underwater reservation MAC using short
      wake-up / contention tones (and orthogonal pilot frequencies in ARDORA)
      before data transmission.

   TCPCLv4
      TCP Convergence-Layer Protocol version 4 (RFC 9174) for reliable BPv7
      bundle transfer over TCP with residence-time expiry.

   Uplink and downlink
      In the coastal examples the uplink goes from ship to shore
      and the downlink from shore to ship. For a satellite link the
      uplink goes towards the satellite.

   VBF / HH-VBF
      Vector-Based Forwarding / Hop-by-Hop VBF — 3D geographic underwater
      routing along a virtual cylindrical pipe toward the sink.

   VDES (VDE-TER / VDE-SAT)
      VHF Data Exchange System — ITU-R M.2092 maritime radio standard uniting
      AIS, ASM, terrestrial VHF data (VDE-TER), and LEO satellite data
      (VDE-SAT).

   VHF
      Very high frequency. Marine VHF radio carries voice and digital
      services such as AIS over the water's surface.

Units and coordinate conventions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- **Simulation time.** With ``simtime-resolution = ns``, one tick is a
  nanosecond. A 25 m flight at 1,500 m/s lasts 16,666,666.67 ticks.
  Expect rounding when comparing a trace with a hand calculation.
- **Depth and height.** In an upward-pointing local frame, depth is
  ``surfaceZ`` minus the node's z coordinate. With the surface at zero,
  z = −15 m means 15 m deep. A negative coordinate alone says nothing
  about depth until you know the surface reference.
- **Global coordinates.** A chart uses latitude and longitude.
  Satellite passes also need altitude. In an Earth-centred, Earth-fixed
  (ECEF) frame, the axes rotate with Earth. A stationary shore antenna
  keeps the same coordinates while the satellite moves across its sky.
- **Power and spectral density.** A receiver threshold such as
  ``-130dBm`` is a power. A noise density in ``WpHz`` is power per
  hertz. Integrate it over the receiver band before comparing the two.
  See :doc:`the acoustic noise example </doc/src/users-guide/ocean-noise>`
  for the conversion from pressure to power in this model.
- **Optical extinction.** ARDORA writes inverse metres as ``per_m``.
  With ``extinctionCoefficient = 0.1per_m`` a 10 m path leaves
  :math:`e^{-0.1\times10}\approx 37\%` of the beam power before
  geometric losses. At 20 m the fraction falls to about 14%.
