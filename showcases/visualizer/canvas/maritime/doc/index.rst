Exploring a survey below the sea surface
========================================

Nereid dives beneath the survey vessel Calypso, turns near the southern
instrument and climbs towards a relay buoy. Pause halfway down. From
directly above, how much of the dive can you see?

The moving contacts follow the first and second lines of a
synthetic BonnMotion trace. The three instruments sit at 120 m.
Use the dashed lines to connect each submerged contact to its
projection at the surface. Solid trails show recent movement.
Then follow a live packet through the same view in ARDORA.

In :ned:`MaritimeSurvey`, :ned:`MarineTraceMobility` supplies the moving
positions. :ned:`MaritimeCanvasVisualizer` draws their trails and their
projections onto the sea surface. Rotate the view while the simulation is
paused. The apparent gap between icons can change, but the recorded
coordinates and distances cannot. In the live examples, check a packet’s
destination in the event log before inferring delivery from an animated line.

From a release build with the OMNeT++, INET and ARDORA environments active, run

.. code-block:: shell

   cd showcases/visualizer/canvas/maritime
   ardora --release -u Qtenv -c General

Open the network canvas, fit it to the window and press Run. In the object
tree, edit the visualizer's **azimuth** between 0 and 90 degrees to separate
contacts that overlap. The camera rotates the recorded trails with the
contacts. At zero degrees X points right and Y points up the chart.

Following live packets
----------------------

Compare the same acoustic transmission at two layers. From the ARDORA root
with a release build, run each command and pause near 2.5 s. Use **Run**
in the network canvas. If Qtenv stops frequently to animate messages
between submodules, turn off message animation in Preferences.

.. code-block:: shell

   cd showcases/maritime/canvas/underwater
   ardora --release -u Qtenv -c Telemetry -r 0
   ardora --release -u Qtenv -c Radio -r 0

At 1 s a ring expands from Nereid as it sends a 72-byte UDP report.
In **Telemetry** the arrow appears when Relay's application receives the
report at about 2.317 s. The delay includes transmission and propagation.
In **Radio** the other four radios also receive the frame without a bit
error. Their nodes do not deliver it to a UDP application.

.. figure:: figures/acoustic-radio.png
   :width: 100%
   :alt: Five radio reception arrows fan out from Nereid to Calypso, Relay and the three seabed sensors.

   **Radio**, run 0. Each arrow points to a receiver. Hover over a path
   for the packet name, size and exact send and reception times.

For surface traffic, start from the ARDORA root again.

.. code-block:: shell

   cd showcases/maritime/canvas/vdes
   ardora --release -u Qtenv -c Broadcast -r 0

In **Broadcast**, run to 60 s and then resume at normal speed. Vega
transmits an Application-Specific Message (ASM) at 60.48 s. Three arrows
appear about 26 ms later. **Positions** isolates AIS frames, **Duplex**
shows terrestrial VDE frames and **General** shows all three services.
These filters leave the traffic unchanged. Radio counts include overheard
frames, including those addressed to another station.

.. figure:: figures/asm-broadcast.png
   :width: 100%
   :alt: Vega sends one ASM broadcast to Aurora, Meridian and North Light.

   **Broadcast**, run 0. The surface chart projects all four stations onto
   the same plane. The header shows the latest reception even after its
   arrow fades.

Using the visualizer in another simulation
------------------------------------------

Add ``ardora.visualizer.canvas.scene.MaritimeCanvasVisualizer`` to the network.
Give it a dedicated 1100 by 740 canvas using ``visualizationTargetModule``.
The opaque background covers the ordinary module layout. Set
``visualizationSubjectModule`` to the subtree containing the mobility models.
Both parameters default to the parent module.

* Match mobility paths with ``vesselFilter``, ``buoyFilter``, ``vehicleFilter``
  and ``sensorFilter`` in priority order. For example, use
  ``*.visualizer.vehicleFilter = "**.survey.mobility"`` for a single survey node.
* Set ``minX``, ``minY``, ``extentX``, ``extentY``, ``surfaceZ`` and ``depth``
  in metres. Depth increases downward from the surface. Leaving the volume
  clears the contact's history.
* Choose a mobility update interval that captures the motion of interest.
  The visualizer samples mobility change notifications. This example uses
  100 ms updates and keeps 500 samples per contact.
* Set ``exchangeMode`` to ``"application"`` or ``"radio"`` to enable the overlay.
  Each network node needs a tracked ``mobility`` submodule. The full path
  of each emitting module must match ``moduleFilter``. Application mode
  defaults to ``**.app[*]`` and matches copies by message tree ID. A gateway
  that constructs a new packet starts a new tree. Radio mode matches by
  transmission ID and defaults to all radios.
* Set ``fadeOutTime`` in simulation seconds. The canvas keeps the most
  recent reception per directed pair, up to ``maxExchanges`` paths.
  Counters include repeated receptions. Matching uses the most recent
  ``maxSubmissions`` sends, even after their rings fade.
* Set ``surfaceView = true`` for a plan view. The same volume limits apply.
  Set ``updateFromDisplayString = false`` on stationary mobility modules
  so the underlying icon layout cannot move a station during a redraw.

The projection scales the axes independently. The sea texture, marker sizes
and icon headings are decorative. The grid represents the configured depth
limit in the underwater view. The original **MaritimeSurvey** example
models movement only.
