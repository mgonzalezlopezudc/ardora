.. _dg:cha:maritime:

Maritime model architecture
===========================

.. image:: ../chapter-art/photorealistic/two-witnesses.svg
   :alt: A local callback at the coast records a broadcast starting. The receiving ship reports delivery later.

The coast station reports success. Almost 96 ms later, the ship receives
the broadcast. Put your delivery counter in that first callback and you can
record a delivery even when there’s no ship in range.

**Decide whose observation you want.** Follow the request through ARDORA’s
C++ modules. At each gate or signal, ask what the module knows at that
instant. Pick a measurement you can still defend if the protocol changes.
For network configuration start with :doc:`../users-guide/ch-maritime`.

Who can report success?
-----------------------

In the :doc:`AIS Message 8 example <ch-maritime-radio>`, a coast station
broadcasts a binary notice to ships using the Automatic Identification System
(AIS). The application supplies the bytes. The medium access control (MAC)
layer schedules a burst. When the radio starts the burst, the application gets
its local result. A ship still has to receive the remaining bits before it can
read the notice.

.. figure:: maritime/owners.svg
   :width: 100%
   :alt: The application passes a request to the MAC. The radio sends a frame to a peer. A local callback and a peer delivery are separate events.

   In a broadcast service, the sender can complete its local operation
   before any receiver has decoded the frame. An acknowledged service
   adds feedback. Keep the receiver's application event in both traces.

Compare this with the :doc:`coastal upload and download
<../users-guide/ch-vdes>`. There, the receiver already has the data
when the sender is still waiting for confirmation. A measurement
called “completion time” could therefore fall on either side of
delivery. Name the event and the node in any new statistic.

A network description (NED) shows which modules can exchange
messages. The configuration chooses the active types. Follow a
request down through those gates, then follow the callback back
to its subscriber. A change to the reported position belongs in
the application. A change to the instant the ship can report it
belongs in the MAC.

.. toctree::
   :maxdepth: 1

   ch-maritime-radio
   ch-maritime-underwater
   ch-maritime-visualization
   ch-maritime-delivery

Locate the change
-----------------

Paths below start in ``src/ardora``. Paths to tests and examples
start at the repository root. Read each row across. The third
column identifies a second observation to check while you change
the code in the middle column.

.. list-table::
   :header-rows: 1
   :widths: 28 37 35

   * - Change
     - Start here
     - Preserve this boundary
   * - Position report contents
     - ``applications/ais/AisReporting.cc``
     - MAC scheduling and slot allocation
   * - VHF equipment sharing
     - ``linklayer/vdes/VdesTransmissionCoordinator.cc``
     - Local equipment admission versus remote reception
   * - Acoustic channel data
     - ``physicallayer/wireless/acousticimport``
     - One departure snapshot for delay and gain
   * - Position estimates
     - ``applications/ranging/exchange``
     - Measurement validity versus simulated mobility
   * - :ref:`Waypoint acceptance <dg:underwater:guidance>`
     - ``applications/ranging/exchange/UnderwaterWaypointController.cc``
     - Estimated arrival versus true position
   * - Anchor selection
     - ``applications/ranging/exchange/SyntheticRangingEndpoint.cc``
     - Predicted information gain versus eligibility to transmit
   * - :ref:`Dock reservation and charging <dg:underwater:docking>`
     - ``applications/underwatercooperation/CooperativePeerApps.cc``
     - Station occupancy versus vehicle power generation
   * - Fleet assignment and leader election
     - ``applications/underwatercooperation``
     - Complete cost rows versus a majority of votes
   * - Survey scene and acoustic wavefronts
     - ``visualizer/osg/scene/MaritimeOsgVisualizer.cc``
     - Event sampling versus display refresh
   * - Relay suppression
     - ``applications/underwaterrouting/UnderwaterForwarder.cc``
     - One identity across copies
   * - Record selection
     - ``applications/maritimevde/MarineMultiBearerGateway.cc``
     - Preview versus committed removal from the queue
   * - Bundle storage
     - ``applications/dtn/BundleStore.cc``
     - Local retention versus encoded lifetime

For the supported combinations and example directories see the :doc:`User's
Guide </doc/src/users-guide/ch-maritime>`. For the mechanics of representing data,
read the sections on packets, tags and sockets in the
`INET Developer’s Guide <https://inet.omnetpp.org/docs/developers-guide/>`_.

Verify the event at both ends
-----------------------------

Run one deterministic case and record the module, simulation time,
identifier and outcome at each step. Choose an identifier that survives
the journey you are testing.

* For a local request, pair its ID with the socket that issued it.
  Two sockets can both issue request 1.
* For a reading forwarded through a gateway, follow
  ``(sourceId, sequence)``. The gateway can create a new UDP packet
  with a different simulation message ID for the same reading.
* At the destination, record when the application can use the data.
  This lets you measure how much time passed after the sender
  reported success.

Follow the :doc:`build instructions </install>` to load the environments
and add a debug build. With INET's debug library already available, run
these commands from the ARDORA root.

.. code-block:: sh

   make -j4 MODE=debug
   tests/run-test tests/protocol/dtn/BundleTcpSession.test tests/protocol/janus/JanusPerReception.test

The runner defaults to debug so that OMNeT++ evaluates ``ASSERT``.
Keep setup and state changes outside assertions. For example, insert a
received frame into the observation map before checking whether the
insertion succeeded. Otherwise a release build skips the insertion.
For a result that must also hold in release, use an unconditional check
such as throwing ``cRuntimeError`` on a mismatch. Run that comparison
with ``MODE=release tests/run-test`` and matching release libraries.

The JANUS fixture checks seven reception cases and the TCP convergence
layer (TCPCL) fixture checks 49 session cases. Each scenario exercises
a different condition. To estimate variability under one condition,
repeat that condition with independent seeds.

For a new deadline rule, test an arrival just before the deadline,
one exactly at the deadline and one just after it. State which cases
should succeed. For instance, an observation at its maximum age has
already expired. A bundle whose whole-millisecond age equals its
lifetime remains valid until the next millisecond. See
:doc:`ch-maritime-delivery` for the conversion between those clocks.

To implement a change, follow the :doc:`development course <../development/60>`
through the :doc:`worked access protocol <../development/64>`.
