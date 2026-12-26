AIS and VDES on arrival in A Coruña
====================================

The passenger ship *Mar de Lúa* asks whether its berth is ready. Two
orange arrows point from shore to ship during the approach. **The first
confirms delivery of the question. The second carries the answer.** How
can you tell them apart in a packet trace?

.. video:: coruna-packets.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: Watch the AIS track grow as the ship rounds the breakwater and exchanges two short messages and two acknowledgements with shore.

Pause the 66-second video at **0:26**. The shore station has acknowledged
the request. What does the crew know about the berth? Play through **0:35**
to read the reply. The chart follows 26 simulated minutes in A Coruña. The
clock shows UTC and the captions count seconds from 08:00 UTC. Chart ©
Instituto Hidrográfico de la Marina. Noncommercial use only. Unsuitable for
navigation.

Download the :download:`interactive replay <../replay.html>` and open it
in a browser. It works offline and opens on **Reply**. Select **From start**
to follow the ship around the Dique de Abrigo, past Marina Coruña and
towards the Muelle de Trasatlánticos. Select **Request** to replay the first exchange.

Which packet answers the question?
-----------------------------------

The Automatic Identification System (AIS) broadcasts the ship's position,
speed and course. Shore plots each received position as a fix. In the
replay, turn off **Route** and watch the dots appear behind the moving
ship. The gaps show how far it travels between reports.

The ship addresses its question to one station using the terrestrial
data service of the VHF Data Exchange System (VDES). On this service,
called VDE-TER, **Message 92** carries short data and requests an
acknowledgement. **Message 13** carries the acknowledgement (ACK).
The two stations swap roles when shore sends the berth update.

.. figure:: coruna-exchange.svg
   :width: 100%
   :alt: Shore acknowledges the request at 251 seconds and sends the berth update at 405 seconds. The ship broadcasts AIS fix 64 before acknowledging the update.

   Read downwards. The time at the tail of each arrow marks the start of
   transmission. The time at its tip marks receipt. Times are rounded to
   milliseconds. Only two of the 194 position reports are shown.

Notice the two packets travelling from shore to ship. At **251.066 s**
the crew knows the request got through. At **405.146 s** the crew learns
that the lines team is ready. The scenario schedules the update separately
at shore. The roughly 154 seconds between those arrivals come from the
scenario's timing and tell us nothing about the port's response time.

Follow the packets in Qtenv
---------------------------

To reproduce the captures, build ARDORA in release mode and run the
following commands from the checkout root.

.. code-block:: sh

   source ./setenv
   cd showcases/vdes/coruna
   ardora --release -u Qtenv -i images -c Arrival -r 0

In the lower log pane select **Message/Packet Traffic**. Press **Ctrl+F5**
for **Run Until**, choose **Fast (rare updates)** to keep the packet log,
and enter the event number given at each stop below. **Next** at the top
names the event about to run. **Sender Event#** at the bottom identifies
an earlier transmission. Select a capture to enlarge it.

1. Find the ship in an AIS report
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stop at **#2305**. In the packet log select an **AIS VHF burst** from
sender event **#2286**. In the left inspector expand **encapsulatedPacket**,
then **dissected data** and **decoded AIS message**. The ship broadcast
this Class A position report on channel B at 250.293 s. Shore recorded
its twentieth fix at 250.318 s.

.. figure:: coruna-ais.png
   :width: 100%
   :alt: Qtenv shows AIS messageId 1, ship identity 224990081, speed 67 and course 1899 beside the track and the seven copies of the burst sent at event 2286.

   The highlighted ``messageId`` is 1. The 227-bit VHF burst contains
   a 21-byte position report. The seven rows marked #2286 are copies
   of one transmission sent to seven simulated receiver inputs at shore.
   The fix counter increases once.

Match ``mmsi = 224990081`` to the ship's Maritime Mobile Service Identity
(MMSI). Divide ``speedOverGround = 67`` and ``courseOverGround = 1899``
by ten to read **6.7 knots** and **189.9°**. Divide the latitude and
longitude by 600,000 to convert the encoded coordinates to degrees.
Here ``26018543`` and ``-5022148`` place the ship at **43.364238° N,
8.370247° W**, just beyond the tip of the breakwater.

2. Inspect the berth request at shore
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stop at **#2323**. Click the red marker at **+0s** on the timeline to
inspect the next packet, then expand **data**. The receiving application
is ``shore.terApp``. The ship submitted this text at 245.000 s.

    Inbound. ETA 08:25 UTC. Request berth status.

.. figure:: coruna-request.png
   :width: 100%
   :alt: The shore application is about to receive Message 92. The Qtenv inspector shows a 45-byte payload and the packet log shows a 235-byte transmission from the ship.

   Follow sender event #2306 from ship to shore. The destination
   ``2240001`` is the numeric form of the shore MMSI 002240001.
   The highlighted ``payload[45]`` counts only the text.

Why does the same request have three lengths? The **45 bytes** of text
plus the 13-byte Message 92 header give the **58 bytes** in the
``VdeTerShortData`` object. The radio sends a **235-byte** frame on
Link ID 17. It includes a one-byte link identifier, the 58-byte message,
172 bytes of padding and a four-byte error check.

The ship waited **5.400 s** for transmission to start at 250.400 s.
The burst itself occupied **25.833 ms**. Propagation added
about **4.4 microseconds**. Shore received the text at 250.426 s.
Most of the delay came from waiting for radio access.

3. Read the first acknowledgement
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stop at **#2345** and click **+0s** again. The arrow now points towards
the ship. Look at ``ship.terMac``, the ship's medium access control
module, and expand **data** and **byte[235]**. Here the inspector shows
the frame as it came from the radio.

.. figure:: coruna-request-ack.png
   :width: 100%
   :alt: Qtenv pauses before event 2345 at the ship. Byte zero is 17 and highlighted byte one is 13. The log shows shore sending an acknowledgement at event 2329.

   Shore sent the ACK at 251.040 s (#2329). Byte 0 identifies link 17.
   Byte 1 identifies Message 13. Bytes 2 and 3 encode its 21-byte
   length. This packet carries no berth instructions.

The chart already says **ACK** while **Next** still shows Message 13.
:ned:`PortCallVisualizer` sees the frame as the radio passes it up.
The MAC then checks the acknowledgement and reports success to the
ship's application at **#2346**, at the same simulation time. The
return took **640 ms** from delivery of the question.

4. Recognise the answer aboard the ship
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stop at **#4397** and select **+0s**. Compare the direction and message
type with the previous capture. The sender is still shore, but now
``ship.terApp`` receives a new Message 92 with its own text.

    Muelle de Trasatlanticos ready. Lines team standing by.

.. figure:: coruna-reply.png
   :width: 100%
   :alt: The Qtenv map shows the vessel turning west. A shore-to-ship arrow accompanies Message 92 with 55 payload bytes and destination 224990081.

   Shore submitted the update at 405.000 s and transmitted it at
   405.120 s (#4380). The ship received it at 405.146 s. The inspector
   shows ``payload[55]`` and a 68-byte message. Shore now awaits an ACK.

5. Check what the sender learned
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stop at **#4447**. In the log, find the ship's AIS Message 3 (#4406)
above its VDE-TER Message 13 (#4430). At 407.491 s shore recorded
**fix 64** while the berth update was still awaiting confirmation.
The orange arrow has display priority, so the AIS count can change
while the chart shows the VDE exchange.

.. figure:: coruna-reply-ack.png
   :width: 100%
   :alt: The ship returns an acknowledgement to shore. Qtenv highlights result 0, VDE_SUCCESS, in the local service indication at shore, with 64 AIS fixes recorded.

   Select **+0s** to see ``result = 0 (VDE_SUCCESS)``. The ship
   transmitted its ACK at 408.800 s. Shore accepted it at 408.826 s,
   **3.680 s** after the ship received the update. The service outcome
   is a local notification to ``shore.terApp``. It uses no radio slot.

Try an expired channel plan
---------------------------

The shore station advertises how to access the local VDE channels.
Shorten the bulletin lifetime from 30 minutes to five, keeping both
submission times unchanged. Run this command in the scenario directory.

.. code-block:: sh

   ardora --release -u Cmdenv -c Arrival -r 0 --result-dir=results/expiry \
       '--*.shore.terMac.bulletinLifetimeMinutes=5'

The first request still succeeds. By 405 s the bulletin has expired.
Shore logs the 55-byte submission, but the ship receives no berth
update before the run ends at 1,560 s. This experiment separates
submitting a message from delivering it.

Reproduce the replay
--------------------

In :ned:`CorunaArrival`, :ned:`VesselTrackMobility` follows the timed
waypoints in ``arrival.csv`` along great-circle segments. The browser
interpolates those short legs in chart coordinates. The ship stops
short of the quay. Run 0 uses seed set 1. Shore receives 199 AIS reports
from the ship, including 142 Message 1 and 52 Message 3 positions.
The other five reports carry static or voyage information.

Run ``python3 replay.py --check`` in the scenario directory to compare
a fresh release run with the embedded data and chart. The script reads
the instantiated track and text from the scalar file, delivery and
completion times from both :ned:`VdeTrafficApp` logs, and AIS observations
from :ned:`AisMeasurementObserver`. Run ``python3 replay.py`` to update
the HTML after a change. The video and Qtenv captures show the original
run and remain fixed.

Chart source
------------

The north-up chart is an unmodified PNG from the
`IHM electronic nautical chart service <https://ideihm.covam.es/portal/servicios-web/>`_,
retrieved on 25 December 2026. The ship, station, labels and tracks are
overlays. Symbols are enlarged for visibility. The vessel, messages,
route and station at the root of the breakwater are fictional.

Chart © Instituto Hidrográfico de la Marina. The
`IHM reuse terms <https://ideihm.covam.es/portal/licencias/>`_ restrict
use to noncommercial purposes. The chart and simulation are unsuitable
for navigation.
