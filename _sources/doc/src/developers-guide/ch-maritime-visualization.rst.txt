Maritime visualization in 2D and 3D
===================================

.. image:: ../chapter-art/photorealistic/one-recorded-turn.svg
   :alt: The same five position samples preserve two turns in both a top-down view and an oblique projection.

Pause a survey in Qtenv. Orbit the camera twice. If the vehicle’s trail
gets any longer, you’ve found a bug you can reproduce without advancing the
simulation clock.

Now let the vehicle turn between two redraws. That turn belongs in the
trail even though you never saw it happen.

ARDORA records motion independently of the display refresh rate. Follow a
mobility notification into a track, then compare how the canvas and the
three-dimensional OpenSceneGraph (OSG) scene draw a transmission.

Simulation events and display updates
--------------------------------------

Record a position when the mobility model emits a signal. Draw
from those saved positions when Qtenv refreshes the view. A camera
movement then changes only the projection. A turn recorded between
redraws survives until the next frame.

.. figure:: maritime/survey-rendering.svg
   :width: 100%
   :alt: Mobility signals feed tracks shared by both renderers. Radio signals feed waves used only by the OSG renderer.

   The canvas and OSG visualizers inherit the same tracking code.
   Each instance stores its own samples. Only the OSG visualizer
   subscribes to the medium for wavefronts. The optional canvas
   exchange overlay listens to applications or radios on the subject.

Replay the same motion at two animation speeds. Compare the saved
positions before comparing pixels. A difference in the number of
redraws is expected. A difference in the recorded track points
suggests that a display callback is sampling or changing model state.
Open :ned:`MaritimeOsgVisualizer` to identify the parameters of
the 3D scene.

Choose the extension point
--------------------------

Start in ``src/ardora/visualizer``. The three source paths below correspond
to three different changes.

* Change how both views classify or sample a moving object in
  ``base/MaritimeVisualizerBase.cc``. For a new role, update the NED
  filter, the ``Role`` enumeration and filter initialization together.
  Check which earlier filters can also match it.
* Change how the 3D model looks in
  ``osg/scene/MaritimeOsgVisualizer.cc``. For example, to replace the
  vehicle hull, follow ``createContact()`` to ``submersible()``. Attach
  the new geometry under ``contact.pose`` with the nose along positive
  local x. The existing transform supplies scale, rotation and position.
* Change the 2D projection in
  ``canvas/scene/MaritimeCanvasVisualizer.cc``. Keep the common samples
  in three dimensions so a change of azimuth can reproject old points.

From mobility notification to rendered contact
-----------------------------------------------

At ``INITSTAGE_LOCAL``, `VisualizerBase <https://inet.omnetpp.org/docs/4.8/api/types/inet.visualizer.base.VisualizerBase.html>`__ resolves the subject and
target. In a GUI run, :ned:`MaritimeVisualizerBase` subscribes to
``IMobility::mobilityStateChangedSignal`` and ``PRE_MODEL_CHANGE``
on the subject. The OSG subclass checks that the target canvas has
no scene and adds a transform named ``Survey`` under the simulation
scene returned by ``TopLevelScene::getSimulationScene()``.

Trace the first notification from ``OceanSurvey.vehicle[0].mobility``
in ``showcases/maritime-osg-underwater``.

1. The OSG signal handler delegates mobility events to the base.
   ``receiveSignal()`` checks the source for `IMobility <https://inet.omnetpp.org/docs/4.8/api/types/inet.mobility.contract.IMobility.html>`__, selects
   the first matching role and keys a ``Track`` by the source component
   ID. The display name can change without changing this key.
2. The handler reads ``getCurrentPosition()`` once. Polling mobility
   from ``refreshDisplay()`` can advance a moving model and emit new
   signals during a redraw. Keep this read in the notification handler.
3. Subtract the origin ``(minX, minY, surfaceZ)`` and divide by the
   volume dimensions, reversing the vertical sign. The starting point
   (66, 93, −43) m becomes (0.22, 0.31, 43/120). A coordinate outside
   the closed unit cube clears the sample deque. Inside, append only
   distinct consecutive samples and retain at most
   ``max(1, trailLength)``. Mark the track dirty.
4. On refresh, ``position()`` maps that sample to (−84, −57, −43) m
   in the scene. The horizontal origin is the center of the survey
   and z = 0 is the surface. Keep the camera transform separate from
   this conversion so contacts and wave origins share a frame.

For a dirty track, ``refreshDisplay()`` looks up the module by ID and
creates its ``Contact`` on demand. The group contains the pose, the
optional label and the trail. The last two samples rotate the model's
x axis into the direction of motion. The trail is a line strip through
the retained positions. Keeping it outside the pose prevents model
scaling from stretching the path. An empty track hides the group by
setting its node mask to zero.

Follow a moving target
----------------------

``updateView()`` moves the survey relative to the trackball's home
view. This leaves the user's orbit and zoom intact. Without a target
the initial translation centers the water column. During a tracked
approach the renderer interpolates the center and eye offset using
``u * u * (3 - 2 * u)``, where ``u`` is simulation time divided by
``approachTime``. The surface does not write depth during the cutaway.
At the end of the approach it resumes depth writes and the world
translates by the negative target position. If the track has no samples,
the view retains its previous transform.

Connect senders and receivers on the canvas
-------------------------------------------

A radio can receive a frame that the MAC later discards because it
was addressed to another node. Should the canvas show that exchange?
The answer depends on which events you pair in
``MaritimeCanvasVisualizer::receiveSignal()``.

* **Application mode** pairs ``packetSent`` with ``packetReceived`` by
  packet tree ID. Use it to see which applications received the packet.
* **Radio mode** pairs ``transmissionStarted`` with ``receptionEnded`` by
  transmission ID. The received frame in the signal details supplies
  the bit error flag. This mode can show a reception even when the
  destination check later fails.

The sender's mobility component ID links each submission to a track.
The history retains the latest sends for multiple receivers. Each
reception replaces the previous arrow for that directed pair.
``refreshExchanges()`` projects the same saved positions as the markers.
It never polls mobility or schedules animation events. The delay in the
header uses the two signal times, independent of the displayed distance.
See ``tests/module/MaritimeCanvasVisualizer_2.test`` for the one-to-five
comparison and a rotation after the sender pulse expires.

.. figure:: maritime/visualizer-coordinate-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel traces OceanSurvey.vehicle[0].mobility from IMobility signal (66, 93, -43) m through unit-cube normalization and cached Track deque to refreshDisplay scene coordinates (-84, -57, -43) m. Bottom panel compares Canvas Application Mode vs. Radio Mode pairing.

   Worked coordinate flow from ``IMobility`` notification to rendered contact
   (top) and the two signal-pairing modes supported by
   :ned:`MaritimeCanvasVisualizer` (bottom).

Draw a transmission
-------------------

When ``radioMediumModule`` is set, the OSG visualizer subscribes to
``IRadioMedium::signalAddedSignal`` on that medium and, when
``displayReceptions`` or ``displayTicker`` is enabled, to
``receptionStartedSignal`` and ``receptionEndedSignal`` on
``visualizationSubjectModule``. These subscriptions and handlers require
``INET_WITH_PHYSICALLAYERWIRELESSCOMMON``. The ``signalAdded`` handler copies
the transmission start time, end time, start position in scene coordinates,
and propagation speed into a ``Wave``. This snapshot keeps the center fixed as
the transmitter moves and avoids keeping a pointer to a transmission after the
callback.

On each refresh ``updateWaves()`` draws two expanding shells. The leading
radius measures how far the first bit has travelled since ``start``. The
trailing radius measures how far the last bit has travelled since ``end``.

The GLSL 1.20 Fresnel shader computes each fragment’s height as ``worldZ =
waveCenterZ + waveRadius * gl_Vertex.z``. It discards fragments above ``z =
0`` and increases opacity near the waterline. The bright rim marks where the
shell cuts the sea surface. When the trailing radius exceeds the volume
diagonal, the visualizer removes both shells. It also removes them if the
speed is zero or negative.

``updateReceptions()`` draws a halo around each receiving contact and updates
the acoustic status display at the lower left. ``contactPosition()`` reads the
stored ``tracks`` so a redraw never asks the mobility model for a new
position.

Trace a VDES frame through the harbor
-------------------------------------

The two runnable directories are ``showcases/maritime-osg-underwater``
and ``showcases/maritime-osg-vdes``. NED package components must be
identifiers. The network declarations therefore live under
``showcases/maritime/osg/underwater`` and ``showcases/maritime/osg/vdes``.
:ned:`VdesRoadstead` extends :ned:`VdesHarbor` and adds a conditional observer.
The **Reference** configuration omits that observer.

In ``visualizer/osg/scene/VdesOsgVisualizer.cc``, ``buildModel()``
reuses the vessel geometry and builds a quay and lighthouse for the
shore role. ``updateLabel()`` displays station names. Both hooks leave
the shared mobility sampling and camera transforms intact.

Follow Vega's broadcast at 60.48 s in the :doc:`VDES showcase
</showcases/maritime-osg-vdes/doc/index>`.

1. The visualizer listens for ``transmissionStarted`` and
   ``receptionEnded`` on the subject subtree. It identifies the service
   from the transmitter's parent radio port. A transmit event increments
   the service counter before the display filter is applied.
2. On reception, use the ``IReception`` object to find the original
   transmission and inspect the frame in the signal details. When
   ``frame->hasBitError()`` is true, the visualizer either skips it or
   records a coral-red error event when ``displayErrors`` is enabled. For
   VDE-TER frames without bit errors, ``classifyVdeTer()`` calls the pure
   const ``vdes::ter::decodeVdeTerFrames()`` helper to separate control from
   data frames and compares any unicast ``destinationId`` against the
   receiving station's ``terMac.stationId`` to dim (or hide, via
   ``displayOverheard``) overheard receptions.
3. Save the simulation time, endpoint positions, and style flags
   (``errored``, ``overheard``, ``isControl``) under a key made from the
   service and the sending and receiving station IDs. A self-pair represents
   a ring. Further frames on a path replace its previous snapshot, and
   significant events are pushed to the three-row HUD ticker. No packet or
   transmission pointer is retained.
4. ``refreshDisplay()`` draws each active path with three layers of
   ``GL_LINE_STRIP`` strokes for the glow. An ``osg::Cone`` arrowhead at the
   midpoint of each reception arc shows its direction. As ships move, the
   visualizer uses ``contactPosition()`` to update ring transforms and arc
   vertices in place. The screen-space legend
   and ticker stay fixed as the user orbits. ``persistence`` controls
   removal. Use ``showcases/maritime-osg-vdes/check.py`` to compare each view
   with the observer-free control, then inspect the geometry in Qtenv.

Clean up and test
-----------------

On a pre-delete notification for a tracked module, ``removeContact()``
detaches its group and the base erases the track. Deleting the
visualizer calls ``preDelete()``. The OSG subclass unsubscribes from
the surviving medium and detaches the world before the base releases
the subject subscriptions and its animation speed request.

* Run ``tests/module/MaritimeCanvasVisualizer_1.test`` for shared
  sampling changes. It rotates the canvas during a vertical dive.
  The two retained points must reproject to (116, 190) and (116, 256)
  with the marker on the latter. This test exercises the canvas path.
* For OSG changes, run the :doc:`ocean survey
  </showcases/maritime-osg-underwater/doc/index>` in Qtenv. Orbit during
  **Dive**, check the transition at 5 s and check the depth at 50 s.
  In **Telemetry**, pause during a wave and orbit again. The radius
  should stay constant while simulation time is stopped.
* Repeat **Telemetry** with the medium path empty. Compare the
  application counts and arrival times with the original run.
  Ordinary Cmdenv runs skip the GUI initialization, so use them as a
  reference for network behavior. Check the actual geometry in Qtenv.

Adding an overlay to the 3D scene
---------------------------------

:ned:`MaritimeOsgVisualizer` lets you switch on four 3D overlays independently.

* ``radioMediumModule`` shows acoustic wavefronts.
* ``opticalMediumModule`` shows directional blue-green beams as cones.
* ``displayDtnTransfers`` shows BPv7 storage beacons and transfer arcs.
* ``displayRanging`` marks each live 3D position fix and draws a vector
  from the estimate to the true position.

The heads-up display has a colour key in the lower left
(``displayLegend``) and a three-line event ticker (``displayTicker``).

The ``DTN CUSTODY`` overlay updates the sender's ring on handoff and
submission. At reception it draws an arc from the most recent sender
if that sender differs from the receiver and the submission is still
within ``dtnTransferPersistence``. With overlapping senders, use bundle
identities in the trace to establish which transmission arrived.

.. figure:: maritime/osg-overlays-pipeline.svg
   :width: 100%
   :align: center
   :alt: Acoustic, optical, bundle and position events feed the scene. The view refresh draws the stored events.

   Observer-only signal-to-OSG-scene-graph pipeline in :ned:`MaritimeOsgVisualizer`.
   Every subscription and scene-graph allocation is gated on ``hasGUI()`` so
   simulation timing, packet delivery, and energy scalars remain strictly
   invariant.

.. note:: Observer-Only Invariance Contract

   Never schedule simulation events, draw from simulation RNG streams, or mutate
   protocol state inside a visualizer callback. Subscribe strictly to read-only
   signals, record display state in lightweight structs, and update OSG nodes
   exclusively inside ``refreshDisplay()``.

Run the same exchange with the overlay off. Match each arc to a
transmission or reception in the trace. To check whether the reading
survived the next queue or bundle transfer, follow it into
:doc:`ch-maritime-delivery`.
