AIS and VDES station architecture
=================================

.. image:: ../chapter-art/photorealistic/waiting-for-a-slot.svg
   :alt: The shore application waits about 653 ms for a slot. The frame occupies the transmitter for another 96 ms.

The ship is still waiting for a 100-byte notice when the coast station
reports success. In this run the notice spends about 653 ms at shore before
the radio starts. The ship needs almost another 96 ms to receive it.

Put your first breakpoint where the application gets its result. Then find
the event that lets the ship read the notice. Trace the Automatic
Identification System (AIS) broadcast through the socket, scheduler and
radio before adding another producer. Other VHF Data Exchange System (VDES)
services may need that same transmitter. The access rules are in
:doc:`../users-guide/ch-ais` and :doc:`../users-guide/ch-vdes`.

Why the callback precedes reception
------------------------------------

A fixed access time division multiple access (FATDMA) allocation
gives the shore station a transmission opportunity. A request can
wait in the station until that opportunity. Once the transmitter
starts, the local service can return a result even if the ship is
out of range.

.. figure:: maritime/ais-request-clock.svg
   :width: 100%
   :alt: The request waits 653 ms at shore before the local success result. The ship gets the report about 96 ms later.

   A 100-byte Message 8 in ``BinaryBroadcastFatdma``, run 0. The transmission
   starts when the local result is reported. The few microseconds of propagation
   are too short to see at this scale.

Tracing Message 8 in ARDORA
----------------------------

In ``examples/ais``, run ``BinaryBroadcastFatdma`` with run number 0
and ``--cmdenv-express-mode=false``. The shore station broadcasts
100 bytes in an Automatic Identification System (AIS) Message 8.
Find these events in the log.

1. At **121 s**, ``shore.app`` logs ``Submitted Message 8 request 1``.
   The application has asked the station to send data.
2. At **121.653333 s**, the radio starts transmitting and the application
   logs ``Message 8 request 1 result 0``. The local request succeeded.
3. At **121.749167 s**, the shore radio finishes transmitting.
4. At **121.749171 s**, ``ship[0].app`` logs ``Received Message 8``.

Subtract adjacent timestamps. The first interval, **653.3 ms**,
belongs to the wait for the slot. The frame occupies the transmitter
for **95.8 ms**. Only about **4 µs** separate the end of transmission
from reception at the ship. For the largest part of this delay,
start in the slot scheduler. For a change to the 100 bytes, start
in the application.

.. figure:: maritime/radio-architecture.svg
   :width: 100%
   :align: center
   :alt: Top panel maps AIS, ASM, and VDE applications through typed sockets, MACs, the VdesTransmissionCoordinator priority gate, and radio ports. Bottom panel plots the four BinaryBroadcastFatdma events from 121.000 s to 121.749171 s.

   Find the application and its socket in the upper panel. In
   the timeline below, the result travels back through the socket
   at the start of the coloured transmission interval. The ship
   can decode the message only at the far end of that interval.

Suppose the ship never logs event 4. Events 1 and 2 would still
look normal. Use event 3 to confirm the burst finished, then trace
the receiving radio before changing the sending application.

How the station builds and schedules reports
--------------------------------------------

Open ``node/ais/AisVessel.ned`` and find the mobility, reporting, MAC and
radio port submodules. ``AisReporting::getMotion()`` reads the vessel’s
navigation state. The MAC supplies the report type and communication state.
``makeReport()`` combines these inputs into an AIS message.

Where is the ship’s antenna? It may be several metres from the point used to
report the ship’s position. The radio can use a separate mobility module for
the antenna. Keep the navigation input to the report unchanged when moving the
antenna to study propagation.

:ned:`AisMac` plans reports and maintains a local ``AisSlotMap``. The receiving
station has its own map populated from what it can hear. To test a scheduling change, place two
ships within range of the coast station but outside each other's range.
Both can choose the same slot because neither heard the other's
reservation. A shared slot map would hide that collision.

In ``linklayer/ais``, ``AisMessage.msg`` defines typed chunks.
``AisMessageSerializer`` encodes the logical payload. ``AisFrameCodec``
handles framing, including stuffing and the frame check. Test a new field
first at the logical bit boundary, then with the radio framing enabled. Two
payloads of the same byte length can need different numbers of transmitted
bits. A reservation must cover the emitted frame.

Inspect a chain in Qtenv
~~~~~~~~~~~~~~~~~~~~~~~~

Expand :ned:`AisRadioPort`. The transmitting radio uses :ned:`AisTransmitter`. The
two listening chains normally use :ned:`AisTunableRadio` with :ned:`AisReceiver`.
Follow the center frequency of the chain that actually decoded the frame.
Retuning the other chain later should have no effect on a stored reception.
``AisSocket::processMessage()`` obtains the frequency from the received
packet's ``SignalBandInd`` tag.

Compare the encoded burst length with the application payload length.
The burst includes framing, so the two lengths can differ. If Qtenv
cannot expand a listening or arrival object through an interface
pointer, use the radio events in the log for timing and the received
packet's tag for frequency. See :doc:`/COMPATIBILITY` for the Qtenv
inspection limitation.

Add a Message 8 producer
------------------------

Open ``applications/ais/AisBinaryBroadcastApp.cc``. The station already
provides a scheduler. Connect the application through ``socketIn`` and
``socketOut`` and follow the socket lifecycle.

1. During local initialization, set the output gate and callback.
2. Call ``bind()`` when the application starts. Binding is asynchronous,
   so wait for ``socketBound(AIS_SUCCESS)`` before scheduling the send.
3. Pass incoming socket messages to ``processMessage()``. Handle the
   application's send timer separately.

In the send event, ``broadcast()`` copies the data into an
``AisServiceRequest`` and returns the request ID you saw in the log.
The first two arguments specify the designated area code (0) and
function identifier (1).

.. code-block:: cpp

   const std::string text = par("applicationData").stdstringValue();
   const std::vector<uint8_t> bytes(text.begin(), text.end());
   const auto id = socket.broadcast(0, 1, bytes);
   EV_INFO << "Submitted Message 8 request " << id << "\n";

For a Message 14 safety broadcast, call ``socket.broadcastSafety("TEST")``.
The service accepts one to 161 AIS six-bit characters (ASCII space through
underscore). Trailing ``@`` characters represent padding. Encoded length
includes bit stuffing, so two texts of equal length can require different
numbers of slots. A mobile request exceeding three slots returns
``AIS_FRAME_TOO_LONG`` through the completion callback.

``AisSocket::send(Packet *)`` rejects generic packets. Implement the typed
callbacks declared in ``linklayer/ais/AisSocket.h``. Their lifetimes matter.

* ``broadcastCompleted(id, result)`` completes the local request. A
  successful handoff says nothing about how many peers heard it.
* ``broadcastReceived(message, frequency)`` receives a borrowed reference.
  Copy fields needed after the callback. The socket owns the incoming
  message during ``processMessage()`` and deletes it on return.
* ``safetyBroadcastReceived(message, frequency)`` receives a borrowed
  Message 14. Copy ``message.getText()`` before returning if you need it later.
* ``close()`` initiates an orderly close from the bound state. A completion
  can still arrive while closing. ``destroy()`` clears the local binding
  immediately. The example cancels its send timer and destroys the
  socket on stop or crash.

For regression coverage see
``M13716AisBinary8Payload.test``, ``M13716AisBinary8Lifecycle.test`` and
``M13716AisBinary8Restart.test`` in ``tests/protocol/ais``.

Observe a receiver without changing it
--------------------------------------

:ned:`AisReporting` emits ``reportReceived`` before deleting the received
packet. A listener such as :ned:`AisVesselTracker` can update its own state
synchronously. Separate the last report time from the last usable position.
An unavailable position in a new report cannot refresh the old position's
validity. For an observer that needs a persistent record, copy the decoded
values while the signal is being delivered.

:ned:`AisNmeaRecorder` converts selected station events to NMEA sentences.
:ned:`AisNmeaUdpApp` exports them through the live UDP example. Preserve
sentence order and line endings when splitting a multipart report.
Upstream INET manages the external UDP socket. Use the loss and
early-stop controls in ``examples/aisnmea/test_nmea_live.py`` to separate
radio loss from export shutdown.

For closed-loop motion, ``MaritimeCoSimulationCoordinator::receiveSignal()``
collects decoded reports. ``exchange()`` passes observations and state to the
controller at a barrier. :ned:`ExternalSegmentMobility` advances the accepted
segment between barriers. Preserve the ordering of reports at a boundary and
validate each endpoint before applying new motion. Compare a recorded run and
its replay with the same barrier interval.

Choose a VDES service
---------------------

``AsmSocket`` provides ordinary and scheduled broadcasts, addressed requests
and geographical delivery. ``VdeSocket`` has short and allocated data
operations. The example in ``applications/vdes/VdeTrafficApp.cc`` selects the
satellite service with ``setServiceProtocol(sat::vdeSatProtocol)`` before
binding. An allocated segment uses ``sendSegment()``. A short message uses
``sendShortData()`` with a delivery mode. Match ``sendCompleted()`` by
issuing socket and request ID.

A ship's station combines multiple schedules on one piece of equipment.
Follow ``VdesTransmissionCoordinator::canAccess()`` while evaluating a
candidate and ``admit()`` when committing to a transmission.
``canUseSharedSatelliteUplink()`` checks the shared-band constraint.
``impairsReception()`` answers a separate receive-side question. Polling a
candidate must not reserve it.

To change terrestrial rate feedback follow ``VdeTerLinkQuality::add()``
through ``recommendedLinkId()``, the receive session and the future
assignment. A recommendation alone does not switch the sender's active burst.
Compare the same application lengths with ``adaptiveMode`` on and off as
described in :doc:`/doc/src/users-guide/ch-vdes`.

Map the station to its radio ports
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``node/vdes/VdesVessel.ned`` select the service first. Enabling a radio
and adding a traffic application are separate choices. This lets a station
listen to control traffic even if it has no application data to offer.

.. list-table::
   :header-rows: 1

   * - Application
     - MAC and port
     - Decision to inspect
   * - :ned:`AsmTrafficApp`
     - :ned:`AsmMac` and :ned:`AsmRadioPort`
     - Does a decoded reservation exclude a candidate?
   * - :ned:`VdeTrafficApp` on the terrestrial service
     - :ned:`VdeTerMac` and :ned:`VdeTerRadioPort`
     - Is the bulletin still valid at the intended transmission?
   * - :ned:`VdeTrafficApp` on the satellite service
     - :ned:`VdeSatMac` and :ned:`VdeSatRadioPort`
     - Is the assigned uplink available on this vessel?

:ned:`VdesRadio` pairs :ned:`VdesTransmitter` and :ned:`VdesReceiver`. Inspect
:ned:`VdesCoSiteRadio` for local equipment restrictions and :ned:`VdesBandNoise`
for noise integrated over the listening band. Changing the bandwidth changes
the integrated background even with a fixed spectral density. On satellite
paths check the prescribed :ned:`VdesSatelliteTrajectory` and the visibility and
range calculation in :ned:`VdeSatellitePathLoss` before changing the decoder.

To trace :doc:`satellite bulletin detection <../users-guide/satellite>`,
start at ``VdesCoSiteRadio::endReception()``. For an attempted
satellite reception that survives the local transmission check,
a positive ``bulletinCorrelation`` enables ``observeTraining()``.
The detector gets a sum of the overlapping training sequences.
The radio emits ``bulletinSS0Offset`` and ``bulletinSS1Offset`` in
chips relative to the attempted reception start. Two arrivals using
one code can produce two peaks while setting only one bit in
``bulletinCodes``. Packet decoding proceeds separately.

In ``tests/protocol/vdes/M20922VdeSatTraining.test`` compare cases
0 and 1. The second transmitter switches from SS1 to SS0. Case 2
restores SS1 and raises the correlation threshold from 0.45 to 0.9.
Check the code mask, the peak offsets and the identities of decoded
bulletins independently.

.. tip:: Key socket and coordinator invariants

   * **Borrowed references:** ``broadcastReceived(message, frequency)`` passes
     a message owned by the socket during ``processMessage()``. Copy any fields
     you need before returning.
   * **Probing never reserves:** Calling
     ``VdesTransmissionCoordinator::canAccess()`` inspects availability without
     locking the front end; only ``admit()`` commits the radio.
   * **Antenna versus navigation mobility:** All radio chains inherit the mast
     mobility provider for RF geometry, while :ned:`AisReporting` keeps reading
     vessel position and motion from navigation mobility.

For a scheduling change start with ``M20922VdesTerSatelliteSharing.test`` in
``tests/protocol/vdes``. In the shared-channel showcase, record the satellite
downlink receipt, the skipped uplink opportunity and the eventual
acknowledgment independently. An unchanged receipt time can coexist with a
much later sender completion.

Repeat the trace with a second service competing for the transmitter. If
the burst starts late, find the reservation that held it up. For a relay
that receives a packet and never sends it on, turn to
:doc:`ch-maritime-underwater`.
