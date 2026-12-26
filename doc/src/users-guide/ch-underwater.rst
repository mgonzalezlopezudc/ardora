.. _ug:cha:underwater:

Underwater vehicle motion, access and routing
=============================================

.. image:: ../chapter-art/users-guide/ch-underwater.webp
   :class: chapter-art
   :width: 100%
   :alt: A yellow glider climbs past an acoustic beacon while two other vehicles survey the underwater canyon.

A vehicle rises toward the surface while waiting to relay a packet.
Which depth explains its forwarding decision?

A pressure reading tells the vehicle how deep it was when it took
the measurement. The sound from a neighbour reaches the vehicle
where it is now. These two positions can lead to different answers
about whether the vehicle should relay the packet.

This chapter develops the geometry and timing behind acoustic
access, forwarding and position estimation. We will apply them
to an ARDORA survey, trace a range measurement through a relay
decision and see how vehicles steer, agree on tasks and share a
charging berth when messages go missing.

The **mobility model** supplies the position used by the acoustic
medium. The vehicle can work with an earlier estimate or have no
usable estimate at all. Record both positions and the age of the
estimate. This lets you measure navigation error without giving
the controller access to the answer.

You can follow the same vehicle through three decisions.

#. :ref:`Where is it safe to travel? <ug:underwater:depth>` Check the
   local seabed and the sign of the depth coordinate.
#. :ref:`When can it transmit? <ug:underwater:access>` Compare the
   time to hear a neighbour with the time to send a packet.
#. :ref:`What can it learn from a reply? <ug:underwater:ranging>`
   Turn travel time into distance, then use several distances to
   locate the vehicle and :ref:`steer it <ug:underwater:guidance>`.

.. _ug:underwater:depth:

Keep every depth in the same coordinate frame
---------------------------------------------

The survey scenarios use a local Cartesian coordinate frame in which **height
increases upward**: the sea surface sits at Z = 0 m, so a
seabed sensor at 30 m depth has Z = -30 m. Even when an AUV at
Z = -10 m is directly overhead horizontally, the vertical
separation is still 20 m, which at 1,500 m/s
adds 20 / 1,500 ≈ 13.33 ms of acoustic transit time.

.. _ug:underwater:access:

Propagation delay and channel access
------------------------------------

Recall the :doc:`two sensors separated by 300 m <sharing>`.
A station listening 150 ms after its neighbour starts still hears
silence. The first energy takes 200 ms to reach it. Compare that
blind interval with the duration of a packet before choosing a
medium access control (MAC) protocol.

Carrier sense multiple access (CSMA) can still avoid transmissions
once the other signal arrives. Reserving the channel first trades extra
control traffic for fewer long overlaps. Assigning separate time slots
trades unused capacity when a sender is quiet for predictable access.
A common clock alone cannot assign slots. Two synchronized senders can
still choose the same one.

Geometry of a forwarding decision
---------------------------------

Why use a relay at all? Two 500 m hops have the same total flight
time as one straight 1 km path at constant sound speed. But each
receiver sees less spreading and absorption on its own hop. The relay
can decode and generate a clean new signal. It also has to receive,
wait and transmit. If each hop succeeds independently with probability
0.9 and there is no retry, both succeed with probability 0.9 × 0.9 = 0.81. Compare
that with the measured success probability of the long hop before
choosing the route.

A receiver needs a rule for deciding whether the extra transmission
helps. **Depth-based routing** (DBR) rewards progress towards the
surface. **Vector-based forwarding** (VBF) measures distance from
a line joining the source and destination. Imagine a cylinder
around that line. A candidate inside the cylinder can participate
even if another candidate is shallower. In hop-by-hop VBF (HH-VBF)
the cylinder starts at the most recent forwarder.

.. figure:: maritime/underwater-routing-geometry.svg
   :width: 100%
   :alt: Three-panel geometric diagram of Depth-Based Routing (DBR), Vector-Based Forwarding (VBF / HH-VBF), and 4-anchor 3D acoustic multilateration.

   Compare the inputs to each rule. On the left a pressure-derived
   depth could be enough to rank relays. In the middle, two relays
   at the same depth can lie on opposite sides of the pipe boundary.
   On the right, the anchors supply the distances needed to estimate
   a full position.

.. _ug:underwater:ranging:

Position from sequential range measurements
-------------------------------------------

A vehicle sends a request to an anchor at a known position. Suppose
the interval from the end of the request to the start of the returning
reply is 240 ms. The anchor waited 40 ms before replying. With matching
clocks, that leaves 200 ms for the sound to travel both ways. At
1,500 m/s, the estimated range is **150 m**. Including the wait would
give 180 m.

Why send a reply? Measuring one-way delay would require comparing
a departure time on one clock with an arrival time on another. An
unknown offset of 10 ms could look like 15 m of extra water. In a
round trip the vehicle measures an interval on its own clock and
the anchor measures its wait on its own clock. Each clock's fixed
offset cancels in the subtraction. A clock that runs fast will still
overstate the duration of its interval.

For each anchor, correct for clock rates and subtract the turnaround
time before calculating :math:`r_i = c\,\Delta t_i / 2`. Here
:math:`\Delta t_i` is the two-way travel time and :math:`c` is the
sound speed. The static estimator looks for a position
:math:`\mathbf{p} = (x, y, z)` consistent with the measured ranges to
surveyed anchors :math:`\mathbf{a}_i`.

.. math::

   \left\|\mathbf{p} - \mathbf{a}_i\right\|_2 = r_i, \qquad i = 1, \dots, N \ge 4

Why use four noncoplanar anchors? A point and its reflection across
the plane of three anchors have the same ranges to all three. A fourth
anchor outside that plane distinguishes the two positions. If the
vehicle moves between replies, the ranges may describe different
positions. Test the geometry first, then introduce motion.

The resulting position estimate is called a **fix**.
Even four anchors can give a poor fix. Picture all four nearly
overhead. Moving sideways changes their ranges very little, so a small
range error can hide a large horizontal error. A small **residual**
(the mismatch between measured ranges and ranges predicted by the
estimated position) tells you that the solution fits the measurements.
It cannot by itself tell you how tightly the geometry constrains it.

.. figure:: maritime/sequential-ranging-trilateration.svg
   :width: 100%
   :align: center
   :alt: Left panel shows a two-way acoustic RTT ladder subtracting 40 ms turnaround from 240 ms to obtain a 150 m range. Right panel illustrates why three coplanar anchors leave a mirror ambiguity resolved by a fourth out-of-plane anchor.

   Two-way acoustic ranging with turnaround subtraction (left) and the 3D
   geometry showing how a fourth noncoplanar anchor resolves the mirror-plane
   ambiguity left by three anchors (right).

Underwater networks in ARDORA
-----------------------------

.. figure:: maritime/underwater-chapter-scenario.svg
   :width: 100%
   :align: center
   :alt: Submerged coastal survey cross-section with Z = 0 m sea surface, bathymetric ridge, contending seabed sensors, multi-hop DBR/VBF relay, four ranging anchors around a moving AUV, surface buoy sink, and cooperative AUV fleet with seabed dock.

   Start at the seabed and trace a reading toward the buoy.
   At the moving relay, pause. Which way is up? Where was the
   relay when it measured each distance? Both questions matter
   even when the acoustic link is perfect.

Begin with a known track. The network can then use the same path
to compare access methods or to measure how far a navigation
estimate drifts. In the first experiment, the question is how much
time and energy the vehicle spends at a sampling site.

Following a survey route
~~~~~~~~~~~~~~~~~~~~~~~~

.. figure:: maritime/qtenv-underwatermobility.png
   :width: 65%
   :alt: Qtenv shows the survey vehicle, sensor and buoy over the bathymetric grid.

   The ``Survey`` scenario in ``showcases/underwatermobility``. The orange line
   projects the prepared 3D vehicle track onto the horizontal plane. Switch to
   the ``Vertical`` configuration to watch depth vary while horizontal position
   remains fixed.

In ``examples/underwatermobility``, check the depth of the seabed along
each leg of the prepared track. Two safe waypoints can lie on opposite
sides of a ridge. The canvas shows the terrain but cannot steer the
vehicle around it.

Run ``Drift`` to inspect displacement by currents. For a route that
includes a pause at a station, open ``waypoint-mission.ini`` in
``showcases/underwatermobility``.

Let a sampling event change vehicle motion and propulsion energy
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose the vehicle can leave as soon as it finishes taking a
sample. What is one second saved at the station worth? Compare
these runs from ``showcases/underwatermobility``.

.. code-block:: sh

   for c in Timeout EarlyCompletion; do
       ardora --release -u Cmdenv -f livepropulsion.ini -c "$c" -r 0
   done

Here :ned:`UnderwaterMissionMobility` guides the vehicle to the sampling site,
waits for either completion or timeout, and then follows the corresponding
departure leg. :ned:`SurveyPropulsionEnergyConsumer` meters mechanical
propulsion separately from radio electronics. Both runs spend 15 s cruising at
4 W (60 J), followed by either 3 s or 2 s of
sampling dwell at 1 W. Total propulsion energy therefore comes
out to **63 J** (``Timeout``) and **62 J** (``EarlyCompletion``)—the exact 1 J
difference isolates the cost of one extra second of station-keeping.

Choose an underwater access method
----------------------------------

Start by asking what each sensor knows. Does it have a synchronized
clock? Does it know which slot belongs to it? Can it hear a neighbour
in time to defer? Each row below uses a different answer.

.. list-table::
   :header-rows: 1
   :widths: 30 32 38

   * - Interface
     - Channel-access decision
     - Key parameters & pitfalls to check
   * - :ned:`AcousticInterface`
     - Transmit immediately when ready (ALOHA)
     - Frame overlap at the receiver
   * - :ned:`AcousticCsmaInterface`
     - Sense local carrier before transmitting
     - Peer-to-peer propagation blind window
   * - :ned:`AcousticSlottedAlohaInterface`
     - Contend only at common slot boundaries
     - ``epoch``, ``slotDuration``, ``probability``
   * - :ned:`AcousticTdmaInterface`
     - Transmit in an assigned slot each frame
     - ``slotCount``, ``assignedSlot``, and guard time
   * - :ned:`AcousticFamaInterface`
     - Reserve floor via slotted RTS / CTS handshake
     - Round-trip delay, control airtime, listening energy
   * - :ned:`AcousticToneAccessInterface`
     - Contend on a separate narrowband tone channel
     - Tone range, synchronization, and dual-radio power

In the :doc:`scheduling experiment </showcases/underwater/scheduling/doc/index>`
two synchronized nodes can choose the same slot. A static assignment
keeps them apart. You still need to check the largest frame.

.. math::

   T_{\text{tx}} \le T_{\text{slot}} - T_{\text{guard}}.

A 2 s slot with a 0.5 s guard allows **1.5 s** of airtime.
The 49-byte report occupies 0.996 s, leaving another 0.504 s
unused before the guard begins. The guard is a minimum allowance.
The actual silence between transmissions also depends on the
frame length. The slotted interfaces check the configured maximum
packet size when they start.

.. figure:: maritime/qtenv-acousticnetwork.png
   :width: 72%
   :alt: Qtenv canvas of the acousticnetwork showcase showing two sensors, a surface buoy sink, and the acoustic radio medium.

   ``Csma`` in ``showcases/acousticnetwork`` opened in Qtenv. The two sensors
   contend for the same buoy over the shared :ned:`AcousticRadioMedium`.

When does a reservation help?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose A and B can both reach a buoy but cannot hear one another.
Each is a **hidden terminal** from the other's point of view. If A
asks for permission and the buoy answers, B may hear the answer even
though it missed the request. That answer lets B defer. Both requests
can still collide, but losing a short request costs less airtime than
losing a long measurement.

This is the idea behind Slotted Floor Acquisition Multiple Access
(FAMA). The **floor** is permission to use the channel. The request to
send (RTS) and clear to send (CTS) cost time even when nobody else
is waiting. Compare delay as well as delivery in the
:doc:`reservation experiment </showcases/acousticfama/doc/index>`.
A broadcast has no single receiver to grant permission. With
``allowBroadcast`` enabled, ARDORA can send broadcast data directly
in a contention slot. Two synchronized senders can still collide.

.. _ug:tone-round:

What can a short tone tell you?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If three instruments all try to send a large observation, let them
announce their intentions first. In ARDORA's pilot-based variant
of T-Lohi, a **pilot** is a short signal in a frequency band assigned
to one station. Hearing energy in two other bands tells a sender
that it has company. The tones carry no measurement data.

.. figure:: pilots.svg
   :width: 100%
   :alt: Three sources use pilots at 10, 10.4 and 10.8 kHz. The relay and buoy have assigned but idle bands at 11.2 and 11.6 kHz.

   Count gaps as well as bands. Five bands of 200 Hz occupy 1 kHz
   in total. With four 200 Hz gaps the outer edges span 1.8 kHz.
   This assignment belongs to the capstone experiment.

In the :doc:`capstone </showcases/maritimecapstone/doc/index>`,
the three sources contend at 1 s. Each detects two other pilots by
1.105 s. Each then draws a number of slots to skip. The random
choice breaks the symmetry that kept them transmitting together.
Two stations can draw the same number, so they check again before
sending. A quiet result is local evidence. A distant or weak tone
can escape detection.

Try the :ref:`access calculator <maritime-explorer-mac>`. The
contention phase ends after 105 ms even if you increase the guard.
A peer 300 m away takes 200 ms to hear a tone. What could it know
by the end of that phase?

Which relay should forward the packet?
---------------------------------------

In these examples, each receiver decides whether to pass on a packet.
The forwarding logic runs above UDP and uses its own rules to choose
relays. The IPv4 routing table alone cannot tell you which relay will
transmit next.

Give each participant a distinct ``originId``. At the source, set the
payload, the maximum number of hops and the age limit. Keep these
settings fixed when you compare forwarding rules.

In ``showcases/underwaterrouting``, compare the dense, sparse and void
topologies. For each packet a relay hears, ask what information it
needs before it can forward that packet.

* **Has it seen the packet before?** :ned:`UnderwaterFlooding` forwards
  the first copy after a small random delay. Count relay transmissions
  as well as distinct deliveries to measure the cost of flooding.
* **Is it shallower than the previous sender?** :ned:`UnderwaterDbr`
  uses depth-based routing (DBR). A relay at 100 m receiving from a
  sender at 200 m makes Δd = 200 − 100 = 100 m of upward
  progress. More progress gives a shorter wait. A deeper candidate
  can cancel its transmission if it hears a qualifying copy in time.
* **Is it close enough to the source-to-sink line?** :ned:`UnderwaterVbf`
  uses vector-based forwarding (VBF). It limits participation to a
  cylinder around that line. Compare ``VbfPipeEdgeEstimate`` with
  ``VbfOutsidePipeEstimate``. A small position error can put a relay's
  estimate outside the cylinder even when its radio hears the packet.
* **What if the previous relay is off that line?** :ned:`UnderwaterHhVbf`
  draws a new cylinder from the previous forwarder to the target at
  each hop. A relay outside the original cylinder may now qualify.
  A gap with no eligible neighbors can still stop delivery.

A shallower relay may hear the packet later than its deeper neighbour.
The :doc:`next chapter <relay-timing>` calculates whether it can still
win the race and prevent a duplicate. Configure positions in metres.
Radius and range parameters ending in ``Mm`` take millimetres.

.. figure:: maritime/qtenv-underwaterrouting.png
   :width: 72%
   :alt: Qtenv canvas of the DbrDense multi-hop underwater routing showcase.

   ``DbrDense`` in ``showcases/underwaterrouting`` opened in Qtenv, showing the
   multi-hop seabed-to-surface relay geometry.

Connecting a ranging system in ARDORA
-------------------------------------

A relay running VBF needs a position in the same frame as the
source and sink. You can supply the distances in two ways.

* Replay ranges from XML in ``examples/syntheticacousticranging`` to
  check the estimated position without waiting for radio replies.
* For live ranging, the initiator queries one anchor at a time. If an
  anchor fails to reply, the initiator waits for a timeout. Earlier
  measurements keep aging during that wait.

From the first request to a position fix
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Follow a distance measurement through a ranging node.
:ned:`SyntheticRangingEndpoint` asks each anchor for a reply in turn.
:ned:`RuntimeRangePositionEstimator` checks the age of the measurements and
how closely the estimated position fits the distances.

An adapter passes the result to :ned:`UnderwaterDbr` or
:ned:`UnderwaterForwarder`. If a relay stays silent, check whether the
estimator published a usable position before inspecting the forwarding rule.

Start with one anchor. In the first row of ``anchorList``, ``2,a,1``
tells the requester to call responder 2, label its range ``a`` and use
a clock rate of 1. The estimator will use that label to look up the
anchor's surveyed position.

Set ``acquisitionMode = "sequential"`` on the initiating
:ned:`SyntheticRangingEndpoint` to poll all four anchors in order.

.. code-block:: ini

   *.requester.endpoint.initiator = true
   *.requester.endpoint.acquisitionMode = "sequential"
   *.requester.endpoint.anchorList = "2,a,1\n3,b,1\n4,c,1\n5,d,1"
   *.requester.endpoint.acquisitionStartTime = 100ms
   *.requester.endpoint.interAnchorInterval = 10ms

The first request starts at 100 ms. After a reply or timeout, the
requester waits 10 ms before moving to the next anchor. A full cycle
also includes the time spent transmitting and waiting for replies.
If a separate coordinator starts each exchange, keep the default
external mode.

Now find ``a`` in ``anchorPositions``. The entry ``a,0,0,0`` places
that anchor at the origin. Supply all four positions in meters in the
same coordinate frame to :ned:`RuntimeRangePositionEstimator`.

.. code-block:: ini

   *.requester.estimator.anchorPositions = "a,0,0,0\nb,4,0,0\nc,0,4,0\nd,0,0,4"
   *.requester.estimator.maxObservationAge = 5.5s
   *.requester.estimator.maxRangeResidual = 0.1m

Two settings control which measurements the estimator can use.

* ``maxObservationAge`` limits the age of each range. In this example,
  a range older than 5.5 s can no longer contribute to the solution.
* ``maxRangeResidual`` limits the root mean square difference between
  the measured ranges and the distances implied by the fitted position.
  A fit with a residual above 0.1 m fails this check.

Even a perfect fit can put the relay in the wrong place. Shift all
four surveyed anchors 1 m upward and the fitted position can move
1 m upward too, leaving every distance unchanged. The next experiment
shows how that kind of error affects forwarding.

Connect the endpoint to the estimator and identify the endpoint as
the estimator's data source.

.. code-block:: ini

   *.requester.endpoint.estimatorModule = "^.estimator"
   *.requester.estimator.producerModule = "^.endpoint"

Use the same frame identifier and reference keys at both ends.
Stopping the requester withdraws its measurements. After a restart,
it needs fresh replies. A new estimate leaves the simulated vehicle
in place. To let a forwarding protocol use the estimate, connect an
adapter as shown below.

Can a worse depth estimate deliver more packets?
------------------------------------------------

In ``showcases/underwaterranging``, the source is physically 120 m deep
but deliberately advertises **34 m** in each packet. The relay is
90 m deep. Depth-based routing (DBR) compares the advertised depth
with the relay's own depth. Predict whether the relay sees upward
progress before checking the three outcomes below:

.. figure:: maritime/dbr-depth-bias-scenario.svg
   :width: 100%
   :align: center
   :alt: Left panel shows vertical depths for DbrIdeal (90 m true relay rejecting 34 m source), DbrReplayBias (biased 4 m estimate advancing 4/4), and DbrLive (live 4 m fix advancing 2/4). Right panel shows the four-module live-depth pipeline.

   Scenario geometry for the depth-bias trap (left) and the four-module
   pipeline that feeds live ranging estimates into :ned:`UnderwaterDbr`
   (right). Delivery counts alone would reward the biased survey.

.. list-table:: Why delivery counts alone can reward a bad depth estimate
   :header-rows: 1
   :widths: 20 24 22 34

   * - Configuration
     - Relay depth input
     - Computed progress (:math:`\Delta d`)
     - Sink outcome (4 packets offered)
   * - ``DbrIdeal``
     - True depth (90 m)
     - 34 − 90 = **−56 m** (downward)
     - **0 / 4** delivered — relay correctly declines
   * - ``DbrReplayBias``
     - Constant biased estimate (4 m)
     - 34 − 4 = **+30 m** (upward)
     - **4 / 4** delivered — bias masks bad source depth
   * - ``DbrLive``
     - Live ranging (anchors shifted 86 m up → 4 m)
     - 34 − 4 = **+30 m** while fix is valid
     - **2 / 4** delivered (readings 1 & 3; fix missing for 0 & 2)

The apparent advantage of the biased estimate comes from the source's
deliberately inconsistent depth. Always measure position error and delivery
separately—a delivery count alone would favor the wrong survey.

To connect the live estimate, use the relay settings from ``DbrLive``.

.. code-block:: ini

   *.relay.liveDepth = true
   *.relay.app[0].dbrEstimateFrame = "tank"
   *.relay.app[0].useLiveDepth = true
   *.relay.app[0].depthAdapterModule = "^.adapter"

The first line enables the relay's ranging components. The remaining
lines tell the forwarder to read depth from the adapter in the
``tank`` frame. When the estimate becomes unavailable, the forwarder
cannot fall back to a configured depth.

In run 0, reading 0 reaches the relay before the first fix at 2.562 s.
A ranging request times out at 5.743 s. The relay loses its fix until
8.215 s, so it also misses reading 2. See the
:doc:`ranging trace </showcases/underwaterranging/doc/index>` to follow
the timeout and recovery on separate data and ranging channels.

What changes when the relay moves?
-----------------------------------

What exactly is wrong with four individually accurate ranges?
Picture a vehicle moving along a straight line between two beacons
100 m apart. It is 40 m from the left beacon when measured. Two
seconds later it has moved 3 m to the right and measures 57 m to
the right beacon. A stationary point cannot be 40 m from one end
and 57 m from the other. The sum is less than the distance between
the beacons.

Move both measurements to the second instant using the known motion.
The left distance becomes 43 m, and 43 + 57 = 100 m. In three
dimensions you need the direction of motion relative to each beacon.
Adding 3 m to every range would be wrong.

The estimator can avoid changing the measured distance. Instead,
translate the earlier anchor by the vehicle's estimated displacement.
At the second instant a **virtual anchor** at 3 m is still 40 m from
the vehicle at 43 m. The real beacon stays at zero.

.. figure:: virtual-anchor.svg
   :width: 100%
   :alt: The first 40 m range is shifted 3 m to the right. It meets the later 57 m range at x equals 43 m.

   Read down the rows. The last row uses both measured distances
   unchanged. The earlier constraint moves with the vehicle.

In three dimensions the same construction shifts each anchor by a
vector. If the vehicle moved east while the beacon lay north, the
range need not have changed much. The vector shift preserves the
distance constraint without assuming that motion was along the line
of sight.

The moving relay in the
:doc:`capstone experiment </showcases/maritimecapstone/doc/index>`
uses three settings together.

1. On :ned:`SyntheticRangingEndpoint`, ``timestampAtMidpoint = true``
   dates the range halfway between the start of the request and the
   start of the returning reply.
2. On :ned:`RuntimeRangePositionEstimator`, ``motionCompensation = true``
   accounts for movement between measurements. The estimator uses the
   simulated mobility model to estimate that displacement.
3. With ``deadReckoningFusion = true``, the estimator can combine a new
   fix with the previous valid fix advanced by the estimated motion.

Connect :ned:`RuntimePositionAdapter` to :ned:`UnderwaterForwarder`
and set ``useLivePosition = true`` on the forwarder. Hop-by-hop vector
forwarding (HH-VBF) can then use the estimated 3D position.

.. figure:: maritime/mobile-ranging-hhvbf.svg
   :width: 100%
   :alt: Four anchors locate a moving relay between a deep AUV and a buoy. With motion compensation the buoy receives all three observations. With a static estimate it receives none.
   :align: center

   Follow the moving relay. The dashed lines to the anchors supply
   the measurements. The green corridor shows where a position
   estimate can qualify the vehicle to forward. The relay can miss
   a forwarding opportunity even when the data packet reaches it.

In ``MobileLocalizedVbf``, the relay reports ``estimateUnavailable = 0``
and the buoy receives all three readings. In ``MobileUncompensatedVbf``
the relay has no usable fix on three occasions and the buoy receives
nothing. Both configurations use live positions.

Which aid mattered? In the :ref:`six controlled runs
<capstone-motion-controls>`, compensating for motion alone restores
all three deliveries on this route. Midpoint timestamping on its own
restores none. You would need position errors to compare the accuracy
of the runs with equal delivery counts.

For a relay, withholding a packet can be the right response to a
missing fix. A vehicle steering between waypoints needs another option.
It must decide how far it can safely rely on its last estimate.

.. _ug:underwater:guidance:

Navigate with uncertain position estimates
------------------------------------------

A range to one beacon tells you how far away it is. It says little
about which way to turn. A motion estimate predicts where the vehicle
should be now. **Sensor fusion** combines that prediction with new
measurements. The difference between the predicted and measured
range provides a correction along the line to the beacon.

Suppose you know your northing and depth quite well, but you could
be 10 m east of where you think you are. You have time for one more
range. Two anchors lie at your depth, both 100 m from your predicted
position. One lies due north and the other due east. Which would
tell you more about that possible error?

.. figure:: maritime/anchor-geometry.svg
   :width: 650px
   :alt: Two possible positions 10 m apart are 100 and 100.5 m from the north anchor, but 100 and 90 m from the east anchor.

   Look down from above. Slide the vehicle east from the open
   circle to the filled one. The line to the northern anchor
   swings through an angle. The line to the eastern anchor
   shortens by the full displacement.

* **North.** The new distance is :math:`\sqrt{100^2+10^2}` m, about
  100.5 m. A range error of a metre could easily hide the change.
  Moving 10 m west would give exactly the same distance.
* **East.** The new distance is 90 m. A 10 m change is easy to
  distinguish at the same precision. Moving west would increase
  the distance instead.

The two ranges illustrate sensitivity in one direction. They would
leave a full 3D position ambiguous. In the :doc:`anchor selection
experiment </showcases/underwaterranging/doc/anchor-selection>` the
vehicle has four anchors. Predicting which one can reduce uncertainty
most helps only if its reply arrives in time.

Between replies, **dead reckoning** advances the last fix by the
estimated motion. A persistent eastward velocity error of 0.1 m/s
adds 6 m of eastward error each minute without correction. Pressure
can help with depth. For nearly uniform density :math:`\rho`, water
pressure above surface pressure grows approximately as
:math:`\rho g d` with depth :math:`d` and gravitational acceleration
:math:`g`. A good pressure reading still leaves the horizontal drift
unobserved.

Choose the estimator by the decision it serves. For a relay that needs
a valid depth or position to forward a packet, use
:ned:`RuntimeRangePositionEstimator`. It combines observations from several
anchors into a fix that can expire. For a survey vehicle that must keep
moving between fixes, use :ned:`UnderwaterPositionFusion`. It updates a
position estimate from displacement, pressure-derived depth and individual
acoustic ranges. It also estimates velocity biases and a common range bias.

In ``showcases/underwaterranging``, compare two
policies on the same four-waypoint route. Use a release build with the
OMNeT++, INET and ARDORA environments loaded.

.. code-block:: bash

   results=$(mktemp -d)
   echo "$results"
   for cfg in RoundRobinWaypoint InformationWaypoint; do
       ardora --release -u Cmdenv -f anchor-selection.ini -c "$cfg" -r 0 \
           --result-dir="$results" || break
   done

Both configurations adapt the time between requests. The second also
uses the filter's predicted information gain to choose an anchor and
defers failed anchors. For a comparison that isolates selection with
fixed timing and no deferral, use ``RoundRobin`` and ``Information`` instead.

.. figure:: maritime/navigation-decisions.svg
   :width: 100%
   :alt: A vehicle 0.60 m from a waypoint with 0.40 m uncertainty can slow its ranging but still needs to move closer.

   An illustrative decision in ``InformationWaypoint``. The filter supplies
   position and uncertainty to the ranging endpoint and the controller.
   The controller computes the distance from that position to the waypoint.

The filter reports uncertainty in metres as the square root of the sum
of its three position variances. This describes the filter's confidence.
The actual position error requires a comparison with simulated truth.

1. **When to range.** At 0.40 m uncertainty the endpoint can leave a
   2 s gap after an exchange. At 0.85 m or above, or if feedback expires,
   it returns to fast acquisition. At or below 0.55 m it relaxes again.
   Between those thresholds it keeps its previous mode.
2. **Which anchor to ask.** The endpoint skips anchors in temporary
   backoff after a failure. With fresh scores it first considers untried
   or overdue anchors, then the range expected to reduce position variance
   most. With stale scores it uses round-robin order among eligible
   anchors. Inspect ``vehicle.endpoint.requestAnchor``
   in both runs. Only ``InformationWaypoint`` also records
   ``anchorSelectionReason`` in this pair.
3. **Whether to accept arrival.** The controller adds 1.5 times the
   uncertainty to the estimated 3D distance. At 0.60 m distance the sum
   is 1.20 m, outside the 1.10 m tolerance. At 0.45 m with the same
   uncertainty the sum is 1.05 m and the controller accepts the waypoint.
   Compare ``estimatedDistance``, ``arrivalMargin`` and ``completedWaypoint``.

A ranging outage and a silent estimator lead to different behavior.
In ``waypoint-navigation.ini``, ``GuardedOutage`` disables the anchors
temporarily. Motion and depth still update the estimate. The vehicle
holds if uncertainty reaches 0.85 m and resumes at or below 0.55 m.
In ``GuardedFeedbackLoss``, the controller waits for a new estimate
once its last one is 0.75 s old. The simulated sensor errors are
synthetic. The margin gives no guaranteed arrival probability, and
bounded movement commands omit propulsion and steering dynamics.

Use the study plots to compare
:doc:`sensor fusion </showcases/underwaterranging/doc/fusion>`,
:doc:`request timing </showcases/underwaterranging/doc/adaptive-ranging>`,
:doc:`anchor choice </showcases/underwaterranging/doc/anchor-selection>`
and :doc:`waypoint accuracy </showcases/underwaterranging/doc/waypoint-navigation>`.
For a first check, look for waypoint 0 in ``vehicle.controller`` at
14.00 s in ``RoundRobinWaypoint`` and 12.75 s in ``InformationWaypoint``
in run 0. Earlier acceptance does not establish smaller position error.
Use ``-r 0..2`` to compare means across the three seeds.

.. _ug:underwater:cooperation:

Choose a cooperative mission
-----------------------------

Suppose three vehicles divide a survey by exchanging bids. Each
needs the full cost table to compute the assignment. If only one
misses a broadcast, two vehicles can start while the third waits.
Electing a leader has a different rule. Two votes can form a majority
of three. The same packet loss can therefore have different effects
depending on what the group has to agree on.

.. figure:: maritime/cooperative-missions-scenario.svg
   :width: 100%
   :align: center
   :alt: Three cooperative AUV acoustic scenarios: three vehicles broadcasting task bids and majority leader votes, crossing vehicles exchanging state for avoidance and formation tracking, and a vehicle negotiating a berth lease and charging confirmation with a seabed dock.

   Three cooperative mission patterns in ``showcases/maritimecooperation``.
   Each isolates a different failure mode when acoustic peer messages are lost
   or delayed.

A vehicle may know its own position exactly and still have an outdated
view of its neighbors. In ``showcases/maritimecooperation``, choose the experiment
by the information that must cross the acoustic channel. These are
independent networks. The waypoint filter above does not automatically
supply their local positions.

.. list-table::
   :header-rows: 1
   :widths: 29 33 38

   * - Experiment
     - Local and remote inputs
     - What happens when information is missing?
   * - :doc:`Task allocation </showcases/maritimecooperation/doc/task-allocation>`
       and :doc:`fleet bids </showcases/maritimecooperation/doc/fleet-autonomy>`
     - Each vehicle computes costs from its simulated position and broadcasts a bid.
     - A vehicle missing a bid holds. Another may have a complete set and commit.
   * - :doc:`Crossing avoidance </showcases/maritimecooperation/doc/avoidance>`
     - The yielding vehicle compares its motion with a peer's reported position and velocity.
     - Stale reports can prevent yielding. After a stop, missing updates can delay resumption.
   * - :doc:`Tracking </showcases/maritimecooperation/doc/observations>`
       and :doc:`formation </showcases/maritimecooperation/doc/formation-docking>`
     - Followers use local mobility and predict a target or leader from successive reports.
     - An expired report makes a follower hold. The next fresh report starts a new track.
   * - :doc:`Leader recovery </showcases/maritimecooperation/doc/fleet-autonomy>`
     - Members exchange positions in heartbeats, then vote in synchronized rounds.
     - A member needs a strict majority of the configured roster to follow a leader.
       One survivor in a fleet of three must hold.
   * - :doc:`Shared docking </showcases/maritimecooperation/doc/energy-shared-dock>`
     - The vehicle checks local energy. The station grants a lease and confirms arrival.
     - An approach can succeed while charging fails. A grant alone supplies no energy.

To see the last distinction, compare these runs with the same initial
battery and berth geometry.

.. code-block:: bash

   results=$(mktemp -d)
   echo "$results"
   for cfg in Docking DockingLostConfirmation DockingCrashCharging; do
       ardora --release -u Cmdenv -f formation-docking.ini -c "$cfg" -r 0 \
           --result-dir="$results" || break
   done
   grep -F 'second.energyStorage residualEnergyCapacity:last' "$results"/*.sca

In the nominal case 3 W for 5 s raises stored energy from 25 to 40 J.
Losing the confirmation leaves 25 J. A crash at 9 s interrupts charging
at about 31.435 J. These runs model packet-controlled permission and
energy transfer. They do not model mechanical capture. For a lost grant
with retransmission, compare the
:doc:`reliable docking controls </showcases/maritimecooperation/doc/adaptive-reliable-dock>`.

Continue with :doc:`relay-timing` to follow two relays competing
for the same packet. Then :doc:`ch-janus` explains how modems can
share a signalling format, and :doc:`ch-bundles` takes the reading
across a gap in connectivity.
