.. _automatic-identification-system-ais:

8. The Automatic Identification System (AIS)
============================================

.. image:: ../chapter-art/users-guide/ch-ais.webp
   :class: chapter-art
   :width: 100%
   :alt: A ferry broadcasts its position as it turns among other vessels between two coastal receiving stations.

The ferry sends a position report. Two stations on the coast have a
clear radio path to it. Only one updates the ship's symbol on its chart.
Which observation would help you explain the difference?

The **Automatic Identification System (AIS)** lets ships broadcast
their identity and motion over very high frequency (VHF) radio. A
broadcast goes out once for all listeners. There is no separate
transmission for the station farther down the coast.

Draw a second vessel close to that station, hidden from the first by
a headland. If it transmits at the same time as the ferry on the same
frequency, the receivers encounter different interference. The very
geography that limited coverage in :doc:`Chapter 6 <horizon>` also limits what
each participant can learn about other users of the channel.

We will read a report and predict a vessel's position from its motion.
In :doc:`Chapter 9 <ais-access>` we will reconstruct what each receiver heard and
how the ships chose their slots.

What does the report tell you?
------------------------------

Recall the :doc:`ferry crossing a tidal stream <chart>`. Its bow
points north but its course over ground is 037°. The station uses
course and speed over ground to predict the ferry's next position.
Its heading tells the station which way to draw the bow.

At 10 knots a vessel covers 10 × 1,852 / 3,600 ≈ 5.14 m each second.
If the last report is 30 s old, it could have travelled about 154 m.
You can calculate that distance without knowing the course. To put
a point on the chart you need a direction too.

AIS is cooperative. A receiver learns what another station reports.
A silent stretch on the chart could mean a missed broadcast. It takes
a separate observation to establish that the ship left the area.
The `US Coast Guard introduction to AIS
<https://navcen.uscg.gov/how-ais-works>`_ describes the navigation
instruments that supply the reports on a real ship.

For example, a receiver that decodes the identity but gets an unavailable
position knows which station spoke without gaining a usable new fix. A
receiver that misses the burst knows neither of those facts from that
burst. This distinction matters when comparing time since reception with
time since the last valid position.

Which equipment is on board?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Think of a **transponder** as the ship's automatic reporting station.
A Class A station sends regular position reports. The Class B stations
in the examples use one of two access methods. A Class B **SO** (self-organizing)
station plans its slots with its neighbours in mind. A Class B
**CS** (carrier-sense) station listens for a clear opportunity
before sending. These labels describe
the equipment and its access rules. The same hull can appear in
different runs with different equipment.

A position report has two audiences. The navigator needs the fix,
course and speed. A neighbouring transmitter can also use information
in the report to plan when to send. A missed report can therefore
affect both the chart and the next round of transmissions.

Decode a position report
------------------------

Imagine that shore decodes a report at 10:00:00 Coordinated Universal
Time (UTC). Its nine-digit Maritime Mobile Service Identity (MMSI),
244001001, tells the tracker which station to update. The report
also gives a valid position, a speed over ground of 10 knots, a course
over ground of 037° and a true heading of 000°.

Assume the report describes the vessel at 10:00:00 and its speed and
course stay constant. Thirty seconds later the predicted position is
154 m from the fix along 037°. Course is measured clockwise from
north, so the eastward displacement is :math:`154\sin 37^\circ`,
about 93 m. The northward displacement is :math:`154\cos 37^\circ`,
about 123 m. Projecting along the heading would miss all the eastward
motion.
This local approximation treats the earth as flat over the short distance.
If the ferry turns during those 30 seconds, the calculation still produces
a point but no longer predicts the actual track reliably. A reception time
alone does not establish when the navigation fix was measured.

What can a coast station ask a ship to send?
-------------------------------------------------------

Beyond periodic position reports, the ``examples/ais`` configurations exercise
shore-to-ship commands, binary broadcasts (Message 8) and safety broadcasts
(Message 14).

Read the message number as a description of the job. A Message 15
asks a station for information. Message 18 carries a Class B position
report. Message 8 broadcasts application data to listeners. If your
application needs an acknowledgment from a named vessel, start with
an addressed message and trace the reply.

A **shore command** in XML gives the simulation time, channel selector
and ITU-R M.1371 Annex 7 payload in hexadecimal. The base station wraps
the payload in an AIS frame.

The message number identifies the AIS message format, while an
application-specific payload may need further identifiers to determine
how its data should be interpreted. For example, Message 8 can carry
the weather and water-level report described below.

For a single vessel, the station uses the channel (AIS 1 or AIS 2) on
which it last heard that vessel. For two vessels, it uses their common
channel or the channel of the only vessel it heard. The station falls back
to the configured channel for broadcasts, for targets it has never heard
and for pairs last heard on different channels.

In time division multiple access (TDMA), stations take turns.
Each minute on one AIS channel contains 2,250 transmission
opportunities called **slots**. Each lasts about 26.667 ms.
A request specifying a reply 40 slots later therefore gives
the vessel about 1.067 s.

A shore station can send a Message 15 interrogation using the same XML
interface. Payload ``3c004b59103a2ca3a52028`` asks vessel 244001001
for Message 18 at an offset of 40 slots. The response uses the poll
channel. An offset of zero lets the station select an opportunity.
The Class B CS profile retries once after 30 seconds if all candidates
were busy. The tested Class B profiles supply both parts of Message 24,
which describe the vessel itself. Part A gives its name. Part B can
carry its call sign, type and dimensions.

Who acknowledges an addressed message?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For **addressed messages**, bind an ``AisSocket`` and wait for network
entry before submitting a request. For example, a Class A application can
call ``addressedBinary(244001002, 2, 1, 0, {0xa5})`` for Message 6 or
``addressedSafety(244001002, 2, "TEST")`` for Message 12. The second
argument is the two-bit sequence number. The returned request ID links
the submission to ``addressedCompleted``. Messages 7 and 13 acknowledge
reception on the VHF data link (ITU-R M.1371-6, § A7-3.5). To confirm
application delivery, observe the peer's ``addressedReceived`` callback.
For example, the simulated Class B CS station can acknowledge a two-slot
Message 12 while its socket accepts only single-slot messages.

If no acknowledgement arrives, the Class A sender can retry up to
three times, with at least four seconds between attempts. A Class B SO
sender ends the request after the first unanswered attempt. Mobile
applications cannot initiate a Message 15 through this socket.

What does a successful broadcast mean?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Applications on Class A, Class B SO and shore stations with a direct
UTC time source can send **Message 8 binary broadcasts** and
**Message 14 safety broadcasts** through an ``AisSocket``. For example, ``broadcastSafety("TEST")`` submits
four AIS six-bit characters. The request ID links the call to
``broadcastCompleted``. A successful result confirms local transmission.
A receiving application gets the text through ``safetyBroadcastReceived``.

The access methods and the slot duration are explained in
:doc:`Chapter 9 <ais-access>`. In brief, random access chooses an opportunity from
a local slot map, while a reservation announces future use to other
stations. The following choices apply to the ARDORA model.

* A mobile station normally uses random access TDMA (**RATDMA**). It chooses up to three
  consecutive slots. The MAC setting ``preferReservedBroadcastAccess``
  defaults to ``false``.
* Set ``preferReservedBroadcastAccess = true`` to use a reservation.
  With incremental TDMA (**ITDMA**), a mobile station announces a
  later burst in a suitable position report. With fixed TDMA
  (**FATDMA**), a shore station uses a block it has already
  advertised, with up to five consecutive slots.
* On a Class B carrier-sense vessel, set ``mac.receiveBinaryBroadcasts = true``
  to deliver single-slot binary broadcasts to applications. This is off
  by default. A bound application can receive single-slot safety broadcasts
  with either setting.

To attach a binary broadcast producer to an existing station, set
``hasApp = true``, choose :ned:`AisBinaryBroadcastApp` for ``app.typename``, and
configure a ``sendTime`` after the 60 s network-entry interval along with an
``applicationData`` payload string. Run the following configurations in
``examples/ais``.

* Run ``BinaryBroadcast`` to observe three source requests at 132 s, 137 s,
  and 146 s.
* Run ``BinaryBroadcastRatdma`` for a 40-byte random-access burst from a ship,
  ``BinaryBroadcastFatdma`` for a 100-byte shore reservation burst, and
  ``BinaryBroadcastItdma`` for an ITDMA announcement embedded in a position
  report.

In ``BinaryBroadcastItdma``, the position report announces an increment of
28 slots. Multiply by the slot duration to predict the delay until the
data burst, 28 × 60 / 2,250 ≈ 0.747 s. A local success confirms only that
the sender handed the message to the radio. To verify delivery, look for
``Received Message 8`` in the receiving application's log.

What does the ship learn about the entrance buoy?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In the :doc:`A Coruña approach </showcases/vdes/coruna/doc/index>`,
compare ``Arrival`` with ``HarbourReports`` in ``harbour.ini``. The
ship and shore still exchange berth messages. The shore application
also submits three kinds of AIS report. The entrance buoy is an
**aid to navigation**, a mark that helps a crew find the channel.
Its off-position flag tells listeners whether it has moved away
from its assigned location.

* **Weather and water level** travel in Message 8. The designated
  area code (DAC) 1 and function identifier (FI) 31 tell the ship
  how to read the next 38 bytes.
  At 235 s the station repeats an earlier zero level. The ship
  keeps −35 cm because its measurement time is later.
* **Aid status** travels in Message 21. A fixed station calls
  ``broadcastAid`` with the mark's identity and 234 body bits.
  The MAC adds the common 38-bit header. In ``aidReceived``, inspect
  the UTC second before interpreting the off-position flag. The
  shore station submits two reports with the same alert bit set.
  At 190 s the UTC second is 60 (unavailable), so the ship displays
  **status unknown** on receipt. At 200 s the second is 59 (usable),
  so the ship can display **off position** for this floating mark.
* **Safety text** travels in Message 14. At 210 s shore sends
  ``ENTRANCE BUOY OFF POSITION``. A crew can read that sentence,
  but it has no identifier for cancelling the separate navigational
  warning in :doc:`Chapter 12 <maritime-services>`.

Try ``MissedCancellation``. When the mark returns, its next position
report changes the aid display. The separate navigational warning
remains active until the ship receives its cancellation.

Choose a receiver model and interpret a vessel track
----------------------------------------------------

Once ships and shore stations are scheduling reports on air, two questions
determine what appears on a shore display. Which arriving bursts decode
cleanly, and how does the shore tracker bridge the gaps between them?

Packet-level reception models
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Each AIS receive channel has its own scalar listening band. The simulator
models RF timing, co-channel interference, and signal power at the **packet
level**, abstracting away raw GMSK baseband waveforms, antenna desensitization,
and adjacent-channel leakage.

Two packet-level reception models are available.

1. **Threshold reception (default)** decides frame success deterministically
   from received signal power and SNIR thresholds.
2. **Calibrated packet-level GMSK error model** evaluates packet survival
   probabilistically from the SNIR profile across the frame, distinguishing
   early interference during the training/synchronization sequence from late
   interference in the payload.

To compare the two receivers side by side, run ``WeakLink`` in
``showcases/ais/phy``. Run 0 configures the monitor radio with
``receptionModel = "threshold"``, whereas run 1 selects ``"gmsk"``. Under the
supplied weak-link geometry, the threshold receiver decodes none of
the 48 reports and the GMSK model decodes 41. Use
``TrainingOverlap`` and ``LateOverlap`` in the
:doc:`AIS reception showcase </showcases/ais/phy/doc/index>` to see how the
timing of an interfering burst within a 26.67 ms slot changes decoding
survival. Even with ``gmsk`` enabled, the model remains packet-level and does
not generate baseband waveform samples.

.. figure:: maritime/ais-tracking-extrapolation.svg
   :width: 100%
   :alt: True ship curved trajectory compared with discrete decoded AIS reports, constant-velocity extrapolation, and tracking error during an outage.

   **Vessel motion vs. shore tracker extrapolation.**
   Start at the fix at 20 s. The report at 30 s is lost and the ship
   turns. The red arrow measures the gap between the prediction on the
   old course and the ship at the same instant. With the 20 s horizon
   from :doc:`Chapter 2 <chart>` the prediction would disappear just
   after 40 s. A new fix reaches shore at 50 s.

Shore vessel tracking and extrapolation
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Set ``enableTracker = true`` to keep a track for each remote MMSI.
Suppose a valid fix arrives at 10 s and the position in the report
at 20 s is marked unavailable. At 25 s the station last heard from
the ship five seconds ago, but its last usable position is already
15 seconds old. The tracker ages those observations separately.

Set ``predictionMode = "constantVelocity"``. Here :math:`t_0` is
when the station **received** the last usable position. Time spent
in transit is absent from the tracker's age. The tracker follows
a path on a sphere using the reported speed and initial course over
ground. For a short leg you can approximate that calculation in local
east and north coordinates using velocity :math:`\mathbf{v}`.

.. math::

   \hat{\mathbf{p}}(t) = \mathbf{p}(t_0) + \mathbf{v}(t_0)\,(t - t_0)

In ``showcases/ais/vesselmobility``, ``TrackedOpposingTraffic`` shows both the shore station's
observed positions and its constant-velocity predictions.

Antenna mast offsets and over-water propagation
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Where is the ship? There are two useful answers. A position report
refers to the navigation fix. The radio signal leaves the antenna.
The two can be several metres apart, especially in height. Moving
the mast should change the path to shore while leaving the reported
fix alone.

Set the radio port's ``mobilityModule`` to the mobility provider for
the mast. All three radio chains then use that geometry. Keep the
navigation mobility module as the source for position and motion
in the report. Try the :doc:`height calculation <horizon>` with
each height and compare the two predictions.

Measure what a station actually knows
-------------------------------------

.. figure:: maritime/ais-harbor-scenario.svg
   :width: 100%
   :align: center
   :alt: The opposing ship lies in both coast stations’ coverage areas. Only Station 1 also receives the Class A ship’s transmission.

   **Why two coast stations can hold different tracks of the same ship.**
   Follow the two arrows from the opposing ship, which lies inside both
   dashed coverage outlines. If it transmits in the same slot on AIS 1
   as the Class A ship, the reports may collide at Station 1. Station 2
   can still decode the opposing ship’s report because the Class A ship
   is outside its coverage. In that case, only Station 2 learns the new
   position and any slot reservation announced in the report.

To record receiver-local observations cleanly without intrusive logging, place
an :ned:`AisMeasurementObserver` module beside the stations in your network.
Its ``sources`` and ``receivers`` expressions match sibling module names.

* Set ``receivers = "shore"`` to restrict recording to a single coastal
  observation point.
* Set ``recordArrivals = true`` to capture *physical* RF arrivals in addition
  to decoded reports.
* Set a positive ``trackerSampleInterval`` to periodically sample the shore
  tracker's estimated positions and ages.

An arrival without a decoded report narrows the search. Check its
power against sensitivity and look for overlapping signals. If a
report did decode, check whether it carried valid coordinates before
expecting the track to move.

For an interactive comparison between ground-truth ship motion and the last
usable shore report, see :doc:`/showcases/ais/vesseltracking/doc/index`. For antenna
height and coordinate conventions, see :doc:`/showcases/wireless/maritimepropagation/doc/index`.

From radio bursts to chart plotters
------------------------------------

A chart plotter usually sees a stream of text records, called
**sentences**, from navigation equipment. NMEA 0183 specifies this
interface. A single radio message can span several sentences. Count
the reassembled message once when comparing the plotter with the
receiver log.

You can replay a recorded voyage as input, export the reports a station
decodes, or compare the two to find gaps in coverage.

* **Import a track.** Use the tools in ``examples/mobility/maritime/scripts``
  and the fleet generator in ``examples/ais`` to replay a voyage. The capture
  importer accepts validated position reports that fit in a single sentence
  of a timestamped NMEA file. Keep the track files together and check the
  scenario manifest for the time window to analyse.
* **Export NMEA 0183 sentences.** In ``examples/ais`` run
  ``ardora --debug -u Cmdenv -c NmeaHarbor`` to write ``shore.nmea``.
  The recorder writes decoded incoming reports as ``!AIVDM`` sentences.
  It uses ``!AIVDO`` for the station’s own reports when its MAC hands
  them to the radio.
  It omits unverified bands and channels outside AIS 1 and AIS 2.
  For live UDP output on Linux, see the loopback example below.
* **Compare receivers.** The exporter in ``showcases/ais/analysis`` writes
  each receiver's observations to separate CSV files. For reference
  payloads, comparisons with external receivers and offline calibration
  replays, see ``tests/protocol/ais``.

Connect a live chart or closed-loop controller
----------------------------------------------

Follow the :doc:`Linux build instructions </install>` through the debug
build. For live UDP output, choose an INET build with
``NetworkEmulationSupport`` enabled. See :doc:`/COMPATIBILITY` for details.

The export targets NMEA 0183 version 4.30. The fixtures check the local
sentence format and recorded receiver output. Verification against the
licensed sentence definitions remains open.

.. figure:: maritime/ais-cosim-nmea-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel shows one-way NMEA 0183 export via AisNmeaRecorder to shore.nmea and live UDP port 40001. Bottom panel shows bidirectional closed-loop co-simulation across fixed simulation-time barriers with session.jsonl record and replay.

   **Read-only NMEA 0183 export vs. closed-loop co-simulation.**
   Follow a report to the chart in panel A: the ship keeps sailing on its
   original course. In panel B the controller can respond to the same
   report with a new heading across the next simulation-time barrier.

**Display a report on a chart.** In ``examples/aisnmea``, start a
local UDP listener on port ``40001`` before launching ``LoopbackNmea``.
Compare the sentences from ``AisNmeaLive`` with the file ``nmea.txt``.
Switch to ``LoopbackMultipart`` for the long Message 8 and the
chart exercise. One broadcast can span several NMEA sentences.
Reassemble them before counting complete reports.

Run ``LoopbackStop`` to stop the UDP stream while the file is still
growing. Then try ``LoopbackLoss``. This time the receiver decodes
no reports, so both outputs stay empty.

**Use a report to steer a ship.** In ``ClosedLoopOperational`` an
external controller and ARDORA stop at agreed simulation times
called *barriers*. In ``AisClosedLoop`` the
:ned:`MaritimeCoSimulationCoordinator` hands over the reports
received during the last interval. The controller
returns motion commands for the next interval. A report received
at 60.157503 s can therefore trigger a turn at the 61 s barrier.

Record the session and replay it to see whether the same inputs
reproduce the manoeuvre. To test whether that particular report
caused the turn, compare with a run that withholds it.

From ``examples/aiscosimulation``, use fresh directories for each run.

.. code-block:: sh

   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir record-output --record session.jsonl
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir replay-output --replay session.jsonl
   python3 run_cosimulation.py --compare record-output replay-output

In the :doc:`AIS showcases </showcases/ais/index>`, compare the reports
each receiver decoded with the reports the controller actually saw.
:doc:`Chapter 9 <ais-access>` explains how ships choose the slots
that produce those observations.

.. tip::

   If a track looks stale, compare the ship's slot log with the coast
   station's decoded report count. A second ship outside the sender's
   range may have transmitted at the same time and interfered at the
   receiver. If the report decoded successfully, check the track-age scalars.

Exercises and sources
---------------------

1. A report contains a valid position and 10 knots over ground. How far
   does a constant-velocity prediction travel in one minute? At 20 knots?
   The distances are about 309 m and 617 m. A turn invalidates the
   straight-line assumption for either calculation.
2. A valid fix arrives at 10 s and an unavailable fix at 20 s. At 25 s,
   report the age of the last reception and the last usable fix. They are
   5 s and 15 s respectively. A missed burst does not establish that the
   transmitter has disappeared.
3. Run ``TrackingOutage`` in the :doc:`vessel tracking showcase
   </showcases/ais/vesseltracking/doc/index>`. Does the ship turn as
   in the sketch? Check ``linear.csv``. The ship keeps moving east along
   the equator. The last fix before shutdown arrives at about 140.264 s.
   With a 20 s horizon the sample at 160 s still has a prediction.
   At 161 s the prediction is missing even though the course is unchanged.

The `ITU-R M.1371-6 recommendation
<https://www.itu.int/rec/R-REC-M.1371-6-202602-I/en>`_ specifies AIS
messages and terrestrial access. The :doc:`AIS implementation notes
<../developers-guide/ch-maritime-radio>` describe the ARDORA model and its scope. The
`US Coast Guard AIS introduction <https://navcen.uscg.gov/how-ais-works>`_
explains the operational equipment and the sources of report data.

How does a report get on the air?
---------------------------------

.. _how-ais-organizes-time-and-channels:
.. _how-many-ships-will-fit:
.. _who-chooses-the-next-slot:
.. _why-two-good-clocks-can-still-give-a-collision:
.. _why-are-ten-second-reports-sometimes-closer-together:
.. _ais-modelling-in-ardora:
.. _a-harbour-with-three-transponders:
.. _measuring-the-first-two-transmissions:

:doc:`Calculate the next slot and test two competing transmitters <ais-access>`.
