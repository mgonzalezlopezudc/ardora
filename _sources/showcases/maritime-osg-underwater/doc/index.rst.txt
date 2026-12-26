Following an acoustic packet in the 3D ocean survey
===================================================

Pause as the turquoise wavefront touches the buoy. Look in the application
log for the survey result. If it’s missing, let the simulation run a little
longer before you start debugging the radio.

The leading edge marks the start of reception. The receiver still
needs the rest of the frame. Follow one transmission from the diving
autonomous underwater vehicle (AUV) in ARDORA's OpenSceneGraph
(OSG) view. Compare the animation with the start and end events
at both radios and the delivery time at the buoy.

In :ned:`OceanSurvey` the vehicle’s UDP application passes a reading to
:ned:`AcousticInterface`. :ned:`AcousticRadioMedium` determines when the burst
reaches the buoy. :ned:`MaritimeOsgVisualizer` draws the transmission, while
the buoy’s radio decides whether to pass the packet up to UDP. Use the buoy’s
application count to check what arrived.

.. figure:: media/overview.png
   :width: 100%
   :alt: Calypso and Relay at the surface, Nereid at 43 m and West, South and East at 120 m.

   Qtenv at the start of **General**. The orange vehicle **Nereid** and the
   surface buoy **Relay** are the two communicating endpoints; the vessel
   **Calypso** and the three seabed instruments (**West**, **South**, **East**)
   provide spatial references for motion and depth.

Opening the survey
------------------

This showcase requires OMNeT++ built with Qtenv, OpenSceneGraph (OSG) support,
and an OpenGL compatibility context supporting GLSL 1.20. All geometry and
shaders are generated procedurally. Follow the :doc:`release build instructions
</install>` with INET's ``VisualizationOsg`` feature enabled. From the ARDORA
root in the same shell, open the survey.

.. code-block:: shell

   cd showcases/maritime-osg-underwater
   ardora --release -u Qtenv -c General -r 0

Switch to the **3D scene** tab in the network inspector. Before pressing
**Run**, drag to orbit and scroll to zoom. The initial cutaway view lets you
see through the water surface across the 300 m × 300 m × 120 m survey volume,
with labels indicating depth below the surface in metres. Because the 3D
artwork is scaled up by a factor of 1.4 for legibility, always read true
distances from the mobility coordinates rather than visual mesh extents.

Substitute any of the other configuration names after ``-c`` to explore
different viewpoints, using normal **Run** so intermediate animation frames
render smoothly. **General** and **Telemetry** keep a fixed overview. In **Dive** and
**Sunset** the camera approaches its target during the first five simulated
seconds. Once it settles, the water surface can hide objects on the far side.

Following the dive
------------------

Launch **Dive**. As the camera catches up with **Nereid**, check its nose lamps
and the trailing amber trajectory line (which traces positions already visited)
to determine its heading and pitch.

.. figure:: media/dive.png
   :width: 100%
   :alt: Nereid pitched down at 60 m, with an amber trail climbing behind the vehicle.

   Qtenv tracking Nereid roughly 16 s into the dive. The camera keeps the
   vehicle centered as its depth increases.

Advance to 50 s and pause: the depth label reads **83 m**. Resume to watch
Nereid pitch upward through the turn and ascend to 26 m by 120 s. Its smallest
vertical clearance above the 120 m seabed instruments is
120 − 83 = 37 m, though remember that acoustic slant range
depends on horizontal offset as well as depth.

.. figure:: dive-profile.svg
   :width: 100%
   :alt: Nereid dives from 43 m to 83 m at 50 s and ascends to 26 m at 120 s.

   Waypoints from the second line of ``survey.trace`` plotted with depth
   increasing downward; a trace coordinate of z = -83 m places
   the vehicle 83 m beneath the z = 0 surface.

Next, switch to **Sunset** and orbit below the surface after 5 s. The camera
now tracks **Calypso** at the surface while Nereid continues along the same
subsea trajectory. Both moving nodes replay BonnMotion traces from
``showcases/visualizer/canvas/maritime``, shared with the
:doc:`canvas survey <../../visualizer/canvas/maritime/doc/index>`.

.. figure:: media/sunset.png
   :width: 100%
   :alt: Side view of Calypso at the surface with a wake behind the stern.

   Qtenv tracks Calypso at about 6 s. The wake, sunlight, vehicle lamps and
   seabed relief help you follow the vehicle. They have no effect on
   propagation or energy calculations.

Both **Dive** and **Sunset** set ``animationSpeed = 12`` so the camera reaches
its tracked viewpoint quickly; all reported times remain simulation times.

Watching the first transmission
-------------------------------

Run **Telemetry** from t = 0. This configuration slows playback to 0.1
simulation seconds per animation second and transmits the first 72-byte UDP
payload at :math:`t_0 = 0.1\text{ s}` (instead of 1 s). Pause near 0.14 s: the
turquoise acoustic shell expands spherically from the exact 3D position where
Nereid *started* transmitting, clipped cleanly at the air-water boundary with a
bright surface intersection rim, even as the vehicle continues moving:

.. math::

   r(t) = c\,(t - t_0), \qquad c = 1500\text{ m/s}

.. figure:: media/wavefront.png
   :width: 100%
   :alt: A turquoise acoustic shell expanding from Nereid, clipped cleanly at the sea surface, with the lower-left acoustic packet ticker showing the transmission.

   Qtenv in **Telemetry** at 0.14 s. The leading acoustic wavefront expands
   from Nereid and is clipped at the sea surface, while the lower-left ticker
   logs the outgoing 135-byte UDP packet.

At t = 0.2 s, the leading edge has traveled only
:math:`r(0.2) = 1500 \times 0.1 = 150\text{ m}`, whereas Relay is roughly
d ≈ 207 m away. The first acoustic bit therefore reaches
Relay at :math:`t_{\text{arr}} = 0.100 + 207 / 1500 \approx 0.238\text{ s}`.
The visual shell fades out after spanning one 3D diagonal of the survey volume
(:math:`\sqrt{300^2 + 300^2 + 120^2} \approx 441\text{ m}`), so its visual
lifetime indicates spatial extent rather than channel occupancy.

.. figure:: first-packet.svg
   :width: 100%
   :alt: Nereid transmits from 0.100 to 1.280 s. Relay receives from 0.238 to 1.418 s.

   First datagram in **Telemetry**, run 0. Sloping edges represent the
   propagation delay of the leading and trailing bits; the receiving
   application can consume the datagram only after the final bit finishes
   arriving.

Even after the leading edge touches Relay at 0.238 s, the application must
wait an additional 1.180 s for serialization to finish. Start with 72 payload
bytes. UDP adds 8 bytes, IPv4 adds 20 and the MAC adds 23. The resulting
123-byte frame follows a 96-bit physical header. The radio sends both at 1,000
bit/s after a 0.1 s preamble.

.. math::

   T_{\text{tx}} = 0.1 + \frac{123 \times 8 + 96}{1000} = 1.180\text{ s},
   \qquad
   D_{\text{e2e}} = \frac{d}{c} + T_{\text{tx}} \approx 0.138 + 1.180 = 1.318\text{ s}

The shells mark where the first and last bits have reached. Look at the ring
around the receiving node to see what the radio is doing. It pulses cyan
during reception, turns green after a clean decode and turns coral red after a
bit error. The lower-left display also lists acoustic events.

.. figure:: media/reception.png
   :width: 100%
   :alt: Emerald-green reception halos surround Calypso, Relay, West, and South after clean decoding while East still displays a cyan active-reception ring, and the lower-left ticker lists the completed RX events.

   Qtenv in **Telemetry** at 1.42 s, just after the trailing edge of the 1.18 s
   frame finishes arriving. Closer contacts (**Calypso**, **Relay**, **West**,
   and **South**) show emerald-green decoded halos, while the more distant
   seabed sensor (**East**) is still completing reception in cyan.

Checking the result
-------------------

From ``showcases/maritime-osg-underwater``, run a full simulation in Cmdenv to
verify the packet totals without waiting for 3D rendering:

.. code-block:: shell

   ardora --release -u Cmdenv -c Telemetry -r 0
   grep -F 'scalar OceanSurvey.vehicle[0].app[0] packetSent:count' 'results/Telemetry-#0.sca'
   grep -F 'scalar OceanSurvey.buoy[0].app[0] packetReceived:count' 'results/Telemetry-#0.sca'

All four configurations transmit **24** datagrams at five-second intervals and
deliver all **24** in run 0. To inspect the first exchange in the OMNeT++
Analysis Tool, open the ``Telemetry`` vector file and compare
``transmissionState`` on ``vehicle[0].wlan[0].radio`` against
``receptionState`` on ``buoy[0].wlan[0].radio``. The first ``endToEndDelay``
sample on ``buoy[0].app[0]`` measures about 1.318 s—the exact sum of acoustic
propagation and airtime derived above.

As a clean control confirming that visualization never alters physics, rerun
**Telemetry** with the visualizer detached from the radio medium and save its
output separately; the turquoise shell disappears while identical packets are
delivered:

.. code-block:: shell

   ardora --release -u Qtenv -c Telemetry -r 0 \
       '--*.visualizer.radioMediumModule=""' --result-dir=results/control

To reuse this 3D scene in your own models, see :ned:`MaritimeOsgVisualizer`. To customize how contacts and
wavefronts are rendered, see :doc:`the renderer walkthrough
</doc/src/developers-guide/ch-maritime-visualization>`.

.. _optical-beam-cones-and-dtn-custody-overlays:

Optical beam cones and DTN storage overlays
-------------------------------------------

:ned:`MaritimeOsgVisualizer` also supports two opt-in 3D overlays for hybrid
seabed-to-shore networks while keeping simulation outcomes strictly invariant:

- **Directional optical beam cones:** Set ``opticalMediumModule`` to an
  :ned:`OpticalRadioMedium` (with optional ``opticalBeamHalfAngle``,
  ``opticalBeamLength``, and ``opticalBeamPersistence``) to render translucent
  blue-green beam cones oriented along each optical transmission.
- **DTN storage beacons and transfer arcs:** Set ``displayDtnTransfers = true``
  (with optional ``dtnTransferPersistence``) to display pulsing amber rings
  for local bundle events and arcs from recent senders to receivers.
  Use the sink's counters to check delivery.
- **Color-coded HUD legend:** ``displayLegend = true`` (enabled by default)
  renders a compact lower-left swatch bar identifying active ``ACOUSTIC``
  (turquoise), ``OPTICAL`` (blue-green), and ``DTN CUSTODY`` (amber-gold)
  overlays alongside the live event ticker.

See **Step 5** of the :doc:`Maritime Seabed-to-Shore Tutorial
</tutorials/maritime/doc/index>` for a complete runnable configuration
combining acoustic wavefronts, optical beam cones, and DTN transfers.

To contrast slow underwater sound propagation with near-instantaneous VHF
activity above the surface, visit :doc:`North Light
<../../maritime-osg-vdes/doc/index>`.
