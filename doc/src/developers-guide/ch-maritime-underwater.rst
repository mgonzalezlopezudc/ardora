Underwater radio and navigation architecture
============================================

.. image:: ../chapter-art/photorealistic/before-the-relay-acts.svg
   :alt: Departure selects channel conditions. After decoding the packet, the moving relay must still decide whether to send it on.

At 9.95 s a packet leaves a transmitter. At 10 s the channel table changes.
At 10.05 s the packet reaches a moving relay. You stop the debugger at
reception and inspect the latest row. In a replay that selects the row at
departure, you’re already one row too late.

The same trap turns up after the relay decodes the packet. Its depth
estimate can expire while it waits to forward. **Record when each decision
used its inputs.** For the geometry see :doc:`../users-guide/ch-acoustic`
and :doc:`../users-guide/ch-underwater`.

Three times in a relay trace
-----------------------------

1. **Departure** selects the channel data for the transmission.
2. **Reception** determines whether a packet can reach the relay's
   forwarding logic. Several listeners may inspect the same result.
3. **Forwarding** can occur later. The relay may lose its position
   estimate or hear another copy during the wait.

Start with a stationary relay and a single packet. Then let the
vehicle cross a channel update while the packet is in flight.
Record the channel lookup time and the age of the position estimate
separately.

Channel lookup in ARDORA
------------------------

.. admonition:: A packet crosses a snapshot boundary

   Suppose a packet leaves at 9.95 s, takes 0.10 s to travel and arrives
   at 10.05 s. The channel table changes at 10 s. In a replay that holds
   each snapshot until the next one, which row supplies the gain?

Use the row in effect at **9.95 s** for both delay and gain. Looking
up gain at arrival would mix two channel states. In
``physicallayer/wireless/acousticimport``, follow the same transmitter
and receiver, in that order, through three steps.

1. :ned:`AcousticChannelData` binds dataset endpoint IDs to radios.
2. :ned:`ImportedAcousticPropagation` calculates when the signal arrives.
   :ned:`ImportedAcousticPathLoss` provides the gain samples for the path.
3. In :ned:`ImportedAcousticMediumAnalogModel`, inspect
   ``computeReceptionPower()``. Center-frequency mode delegates to INET.
   In frequency-resolved mode, ARDORA divides the signal band into ten
   cells and integrates the gain curve within each cell. A narrow dip
   between cell edges can therefore affect the received power.

To add an importer, convert the external format offline. Validate
the manifest, coordinate system, time bounds, direction and frequency
support before running the simulation. Start with
``AcousticChannelBinding_1.test`` and ``AcousticMobileBinding_1.test``
in ``tests/module``. Use a static direct path to check delay and a
moving transmitter to check snapshot selection. Give the return
path a different gain so that exchanging the endpoint IDs will
change a measurement.

The analytical noise module :ned:`AcousticBackgroundNoise` accepts shipping
activity and wind speed. Its spectrum covers 1 to 50 kHz. Keep absolute power
conventions consistent with :ned:`AcousticReceiver`. In
:ned:`ImportedAcousticRadioMedium`, ``mobileReplay`` selects moving endpoints.
:ned:`MobileAcousticMobility` obtains its trajectory from the validated endpoint
ID. The optional ``interpolateSnapshots`` setting applies only inside
qualified mobile intervals. Test a boundary and a gap in addition to an
interior point.

Commit a stochastic decision once
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Imagine that adding a listener changes which packets arrive. Check
whether reading a reception result draws a new random number.
:ned:`AcousticPerMedium` and :ned:`AcousticPerReceiver` make one decision
for a given radio and transmission. Every observer sees that decision.

1. The medium authorizes the whole-signal decision for the receiving
   radio and transmission. Its public getters require an existing
   cached decision.
2. ``AcousticPerReceiver::commitDecision()`` checks possibility and
   attempt. A skipped signal leaves the attempt counter unchanged.
3. For an attempt, select minimum or mean linear SNIR using the profile.
   Look up the predicted packet error rate. At zero and one the
   outcome is deterministic. Intermediate values consume one draw
   from the receiver's local RNG 0.
4. ``computeReceptionResult()`` propagates the prediction into the
   result. A listener should inspect that result without resampling.

Run ``AcousticPerReceiver_1.test``, ``ImportedAcousticPer_1.test`` and
``tests/protocol/janus/JanusPerReception.test`` when changing this path.
Check the number of random draws and the next access decision as
well as the delivery count. For example, a JANUS receiver that misses
a repeat announcement also misses the reservation. It may transmit
during the repeat even though the original interference has ended.

For a new profile begin at :ned:`AcousticPerRadio`. Its
:ned:`AcousticPerTransmitter` and receiver must agree on the service length and
timing before the error table is meaningful. For JANUS, :ned:`JanusApplication`
feeds the MAC. The ordinary :ned:`JanusTransmitter` and :ned:`JanusReceiver`
implement baseline framing and reception. :ned:`JanusPerRadio` pairs
:ned:`JanusPerTransmitter` and :ned:`JanusPerReceiver` to keep the phased signal
and one whole-frame error decision together.

.. figure:: maritime/underwater-phy-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel shows a packet leaving at 9.95 s reading the same departure-time snapshot for delay and 10-cell band gain even though the table changes at 10.00 s. Bottom panel shows AcousticPerMedium authorizing one cached RNG-0 decision shared across MAC and observers.

   Two core underwater PHY invariants: delay and gain always evaluate the
   channel snapshot active at *departure* (top), and each stochastic PER
   decision is committed and cached once so listeners never alter RNG streams
   (bottom).

The opt-in ``twoBandBpsk`` branch in ``AcousticPerReceiver::commitDecision``
averages dimensional linear SNIR separately over two adjacent half-open
bands and the whole arrival interval. Keep the two lookups inside one
authorized attempt. A separate random draw for each band would change
the stream seen by later packets. For imported data set
``analogModel.attenuateWithCenterFrequency = false`` to preserve the spectrum.

For 008-50, ``JanusEnvironmentalRequest`` maps the application field before
``JanusApplication`` calculates the baseline CRC. Match Table XXV bit
positions when extending it. Keep unsupported requests observable at
the station and test malformed baselines separately with a raw injector.

Respect the frame boundary
~~~~~~~~~~~~~~~~~~~~~~~~~~

A duration change in :ned:`FixedAcousticModemTransmitter` must agree with the
paired receiver, the medium duration bound and the energy consumer's active
interval. For the optical model, ``OpticalPathLoss::computeLinkGain()`` uses
transmitter and arrival geometry. Inspect the modeled axes when testing beam
and field-of-view limits. Exercise the aligned case, then rotate just the
receiver. ``OpticalGeometryComposition_1.test`` and
``OpticalUdpInterface_1.test`` check different layers of that path.

:ned:`FixedModemTimingTx` filters the service unit before
:ned:`FixedAcousticModemRadio`. Its :ned:`FixedAcousticModemReceiver` and
transmitter do not add a generic PHY header. On optical links
:ned:`OpticalRadioMedium` uses :ned:`OpticalPropagation` for transit time. A change
to beam geometry belongs in the gain calculation. A change to the power
decision belongs in :ned:`OpticalReceiver`.

Extend channel access
---------------------

``linklayer/acoustic`` contains the slotted ALOHA and TDMA MACs. Both use
``AcousticSlotTiming``. A slot calculation has to handle an empty queue, a
packet arriving exactly on a boundary and a previous transmission using that
same boundary. Check the maximum PHY duration against the slot minus its
guard at initialization.

For request/grant access follow ``linklayer/acousticfama``. For the separate
contention band follow ``linklayer/acoustictlohi`` and
``physicallayer/wireless/acoustictone`` together. A tone changes access state
even when no data packet is decoded. Compare idle power with and without the
tone radio before attributing an energy difference to fewer data
transmissions.

Trace :ned:`AcousticSlottedAlohaMac` and :ned:`AcousticTdmaMac` with the same
packet readiness times to isolate slot selection. :ned:`AcousticFamaMac` needs
the identity of a DATA transmission to associate it with the reservation.
:ned:`AcousticFamaIdentityRadio` can expose that identity separately from
whole-frame success. :ned:`AcousticToneAccessMac` instead uses the dedicated
:ned:`AcousticTonePort`. Its :ned:`AcousticToneObserver` observes a contention
round on a band separate from the data channel.

In :ned:`JanusMac`, follow ``acquirePacket()`` into ``startOrdinaryAccess()``
and ``completeObservation()``. A pending single repeat has its own timer.
Check both a matching follow-up and a missing one. Emergency eligibility
depends on the FIFO head. Searching farther down the queue would change the
modeled service discipline.

Publish a position estimate
---------------------------

.. figure:: maritime/depth.svg
   :width: 100%
   :alt: Anchor exchanges feed a local estimator and depth adapter. A relay hold outlives the original fix and must be canceled.

   An illustrative hold starts under fix A. Fix B is available before
   the planned transmission, but it cannot extend A's validity. Test
   equality at the original deadline as well as a late timer.

The ranging components use a local producer and explicit module paths. In
``applications/ranging/exchange``, the sequential
:ned:`SyntheticRangingEndpoint` advances on response or timeout and passes a
committed ``SyntheticRangeObservationGroup`` to
``RuntimeRangePositionEstimator::acceptObservationGroup()``. Keep the
initiator's reference IDs and coordinate frame consistent with the survey. An
unknown reference and an unavailable observation are different inputs.

The estimator validates the producer, solves the static geometry and
schedules reevaluation at expiry. The signal ``positionEstimateChanged``
tells the adapter to read ``getResult()``. In
``applications/ranging/runtime``, ``RuntimeDepthAdapter::synchronize()``
subtracts estimated height from the configured surface, converts to
millimeters and calls ``updateLiveDepth()``. An unusable result leads to
``withdrawLiveDepth()``. Keeping this in an adapter allows static depth and
prepared traces to use the same forwarder.

:ned:`UnderwaterForwarder` keeps the chosen depth and estimate expiry with a
pending DBR transmission. ``scheduleNext()`` considers that expiry alongside
the holding timer. ``expire()`` removes an invalidated candidate even if
another fix is now available. A withdrawal also clears pending work. Check
``tests/protocol/ranging/SyntheticMultiAnchorExchange.test`` and
``tests/protocol/underwaterrouting/LiveDbrDepth.test``, then compare the
three runs in :doc:`/doc/src/users-guide/ch-underwater`.

Use :ned:`SyntheticRangeReplay` for a prepared input without a live exchange.
For the live comparison, :ned:`RuntimeRoutingRecorder` records the estimate and
forwarding path. Align events on simulation time before attributing a missing
transmission to a failed range.

.. _dg:underwater:guidance:

Trace an estimate to a waypoint decision
----------------------------------------

Start with :ref:`the two waypoint runs <ug:underwater:guidance>`.
In ``InformationWaypoint``, one position update drives two independent
decisions at once: where the vehicle moves next, and which acoustic anchor it
polls next. Before editing either policy, trace which module owns each signal
in ``src/ardora/applications/ranging/exchange``.

.. figure:: maritime/fusion-guidance-loop.svg
   :width: 100%
   :align: center
   :alt: Closed-loop diagram from UnderwaterNavigationSensor through UnderwaterPositionFusion into UnderwaterWaypointController and SyntheticRangingEndpoint, with the worked 12.75 s waypoint acceptance check.

   Closed-loop signal flow in ``InformationWaypoint``. The fusion filter always
   subscribes to :ned:`UnderwaterNavigationSensor` rather than directly to
   :ned:`SyntheticRangingEndpoint` so synthetic sensor errors are never
   bypassed.

1. **Sample.** In ``UnderwaterSensorFusion.cc``,
   :ned:`UnderwaterNavigationSensor` reads simulated motion and emits
   ``navigationSample`` every 0.25 s. It also receives ``observationGroup``
   from the ranging endpoint and emits a group with synthetic measurement
   errors. The filter subscribes to the sensor. Subscribing directly to the
   endpoint would bypass those errors.
2. **Update.** In the same file, ``UnderwaterPositionFusion::receiveSignal()``
   copies valid range values and timestamps into a pending list.
   ``processSample()`` assigns each usable range to the nearest retained
   sample and replays the filter from the earliest affected sample.
   A range older than the history or beyond ``maxRangeAge`` is discarded.
   The filter emits ``positionUncertainty`` and then ``positionEstimate``.
   The estimate is a local object. Copy any fields needed after the
   synchronous signal callback returns.
3. **Move.** In ``UnderwaterWaypointController.cc``, the controller checks
   frame, timestamp and finite values before scheduling estimate expiry.
   While uncertainty is too high it commands a hold, even inside the
   arrival radius. Otherwise it compares ``estimatedDistance`` plus
   ``arrivalMargin`` with ``arrivalTolerance``. On acceptance it emits
   ``completedWaypoint`` before advancing the index. The subsequent
   ``commandX/Y/Z`` components can already target the next waypoint.
   A zero command calls ``hold()``. A nonzero command calls ``moveBy()``.

For example, at 12.75 s in run 0, the estimated distance to waypoint 0 is
0.053 m and the margin is 0.989 m. Their sum fits within 1.10 m.
Uncertainty is 0.659 m, between the two thresholds, so the existing motion
state matters. Use ``navigationState`` to distinguish a hold from a missing
estimate. Check true arrival error separately with
``showcases/underwaterranging/check_waypoint_navigation.py``.

Change how the next anchor is chosen
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``SyntheticRangingEndpoint.cc``, ``advanceAcquisition()`` selects a gap
after exchange completion. A switch to fast acquisition can advance a
pending timer. A switch to relaxed acquisition leaves an already scheduled
request in place. The controller's estimate expiry and the endpoint's
uncertainty expiry are independent timers.

With information selection or failure backoff enabled, ``startRequest()``
calls ``selectAnchor()`` before transmission. Skip anchors still in backoff.
If all are deferred, schedule the earliest retry and emit
``anchorBackoffWait``. With fresh scores, prioritize untried or overdue
anchors. For a gain-based choice require a snapshot newer than the
candidate's last successful response. Fall back to the first eligible
anchor in rotation when no score applies. Preserve the rotation order
for ties.

A beacon has stopped answering. Is it worth waiting five seconds before trying
that beacon again? In ``showcases/underwaterranging/anchor-selection.ini``
compare ``RoundRobinSingleOutage`` with ``RoundRobinDeferredSingleOutage``.

With ``anchorFailureBackoff`` set to 5 s, the mean number of failed
observations falls from six to three. Yet the root mean square position error
rises from 0.615 to 0.658 m. Check which anchors the vehicle called and when.
The neighbouring ``check_anchor_selection.py`` script reconstructs those
choices and checks for fewer failures on each seed.

.. _dg:underwater:docking:

Trace a lost docking confirmation
----------------------------------

In ``showcases/maritimecooperation/formation-docking.ini``, ``first.app[0]``
is the station and ``second.app[0]`` is the vehicle. Run the
:ref:`three docking controls <ug:underwater:cooperation>` and align
``dockMessageSent``, ``dockMessageReceived`` and ``dockState`` on each peer.
Inspect ``chargingPower`` on the vehicle. The relevant handlers are in
``src/ardora/applications/underwatercooperation/CooperativePeerApps.cc``.

.. figure:: maritime/lost-confirmation.svg
   :width: 100%
   :alt: The station receives the arrival and sends confirmation. The vehicle never receives it and draws no charging power.

   In ``DockingLostConfirmation`` the acoustic noise burst covers the
   confirmation. The station and vehicle disagree about the state of
   the exchange until the 20.5 s lease deadline.

- **Reservation.** ``CooperativeDockApp::grant()`` records the request,
  enters ``RESERVED``, schedules the lease deadline and sends a grant.
  On a matching arrival within tolerance, the station enters
  ``OCCUPIED`` and sends confirmation (message type 4) at 6.653 s.
- **Permission.** In ``Docking`` the vehicle receives type 4 at 6.855 s.
  ``CooperativeDockingVehicleApp::receiveDockMessage()`` checks the token,
  deadline and waiting state. Charging and clearance must finish strictly
  before the deadline. The vehicle enters ``CHARGING`` and
  ``setCharging(true)`` emits ``powerGenerationChanged``. The station
  becomes available on receipt of the release at 13.559 s.
- **Loss.** In ``DockingLostConfirmation``, type 4 appears only on the
  sending side. The vehicle stays in ``AWAITING_CONFIRMATION`` until
  timeout. Expect no charging power transition. The station frees the
  berth on lease expiry.
- **Crash.** In ``DockingCrashCharging``, the vehicle crashes at 9 s.
  ``CooperativePeerApp::handleCrashOperation()`` dispatches to the vehicle's
  ``stopControl()``. Its ``haltManeuver()`` cancels the step timer and
  turns charging off. The recorded power falls from 3 W to zero while
  the station still waits for lease expiry.

Use ``check_formation_docking.py`` beside the INI to check both peers'
state sequences and the battery trace. For fleet decisions, follow
``CooperativeFleetTaskApp.cc`` for cost rows and
``CooperativeFleetFormationApp.cc`` for heartbeat and vote handling.
A missing row prevents local assignment. An election can succeed
without every member if a candidate has a strict majority.
See the :doc:`navigation studies </showcases/underwaterranging/doc/index>` and
:doc:`fleet experiments </showcases/maritimecooperation/doc/index>` for worked examples.

Respond to a sampling request
-----------------------------

:ned:`UnderwaterMissionMobility` enters its dwell phase and emits
``sampleRequested`` with a local request ID. The example
:ned:`UnderwaterSampleCompletionTimer` schedules a reply. A matching
``UnderwaterSampleCompletion`` at ``sampleCompletedIn`` during the dwell
selects the completed leg. The existing phase timer performs the transition.
A late reply cannot alter a departure already in progress.

Subscribe to ``underwaterMissionPhaseChanged`` for phase-based loads, as
:ned:`SurveyPropulsionEnergyConsumer` does. Check the integral of each power
interval, including the final parked state. For a prepared three-dimensional
BonnMotion track, verify the very first position and velocity before
inspecting later mobility notifications. The initial Z coordinate determines
which links can exist at simulation time zero.

Repeat the run with the display enabled. Compare the times of the channel
lookup, reception and forwarding decision. Use
:doc:`ch-maritime-visualization` to trace any difference back to the 2D
canvas or 3D OpenSceneGraph callbacks.

Trace a sensing or transfer decision
------------------------------------

Use ``OceanSensor`` for a fixed station. It computes a point measurement,
then calls ``MarineObservationSource::reportSample`` on the same path as
a numeric trace. The sample sequence advances even on suppression.
The individual record maps Celsius to unit 1, oxygen in mg/L to 2,
salinity in g/kg to 3 and chlorophyll in µg/L to 4. Match the sink's
``numericUnit`` to the sensor's ``quantity``. Batches retain the Celsius
format. In ``showcases/livingocean/pilots.ini``, ``WrongPort`` shows why
gateway forwarding alone cannot verify the receiving application.

Watch ``measurement``, ``intervalReason``, ``nextInterval`` and
``extraSampleAt`` to separate regular acquisition from a neighbour alert.
A remote interval write becomes effective after the next regular sample
strictly later than the command. Test this with ``OceanControl.test`` in
``tests/protocol/oceanaccess``. A buoy-side ``OceanEstimate`` subscribes to
gateway admission, retains one value per configured station and tests age
from acquisition. The evaluator assigns grid points and supplies field truth.

Under ``src/ardora/applications/oceanaccess``, ``OceanPeer`` owns the UDP
socket and trial timers. ``TimedPeer`` maps timestamps, schedules arrivals
and reports acoustic triggers. ``DistanceAccess`` handles request, clearance
and warning frames. ``VoidPeer`` discovers a two-hop escape from a depth
minimum. These bounded trials use the immediate acoustic interface.

Under ``oceantransfer``, ``OceanTransferSender`` uses the selected link
from ``UnderwaterProbeApp`` for one burst. Keep the generation, checksum
and acknowledgement bitmap across link changes. The receiver retains
terminal outcomes until expiry so a repeated segment can elicit a
verified reply without a second delivery. ``OceanTransfer_1.test``
exercises both directions. The separate power trials use a wake receiver
or a trace-driven generator with a switchable load.
