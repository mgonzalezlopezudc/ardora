Automatic Identification System (AIS)
=====================================

.. image:: ../chapter-art/users-guide/ch-ais.webp
   :class: chapter-art
   :width: 100%
   :alt: A ferry broadcasts its position as it turns among other vessels between two coastal receiving stations.

A ferry sends a single position report. Two coast stations have the ferry
in range. One moves the symbol on its chart. The other leaves it where it
was.

The first station has already ruled out one explanation. The ferry did
transmit. Find the slot it used and check what else each station heard in
that slot.

The **Automatic Identification System (AIS)** lets ships broadcast their
identity and motion over very high frequency (VHF) radio. Two ships can
choose the same transmission slot. Build a mixed fleet in ARDORA and trace
a position report from the ship’s choice of slot to the receiving
station’s chart plotter.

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

Which equipment is on board?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Think of a **transponder** as the ship's automatic reporting station.
A Class A station sends regular position reports. The Class B stations
in the examples use one of two access methods. A Class B SO station
plans its slots with its neighbours in mind. A Class B CS station
listens for a clear opportunity before sending. These labels describe
the equipment and its access rules. The same hull can appear in
different runs with different equipment.

A position report has two audiences. The navigator needs the fix,
course and speed. A neighbouring transmitter can also use information
in the report to plan when to send. A missed report can therefore
affect both the chart and the next round of transmissions.

How AIS organizes time and channels
-----------------------------------

How can ships share a channel without a central scheduler? Each ship
uses a clock synchronized to Coordinated Universal Time (UTC) to
identify transmission slots. In **time division multiple access**
(TDMA), different stations take turns on the same frequency.
Terrestrial AIS uses two 25 kHz VHF channels. **AIS 1** is centred
at 161.975 MHz and **AIS 2** at 162.025 MHz. Both use Gaussian
minimum shift keying (GMSK) at 9,600 bit/s. Each channel has
**2,250 slots per UTC minute**. Divide the minute by the number
of slots to find the duration of one slot.

.. math::

   T_{\text{slot}} = \frac{60\text{ s}}{2{,}250} \approx 26.667\text{ ms}

That interval spans 256 bit periods at 9,600 bit/s. Only part of it
carries the report. The transmitter needs time to ramp up, the receiver
needs a training sequence and frame boundaries, and the burst includes
a checksum and a guard interval. A routine position report fits in
one slot. A longer binary broadcast in these examples can occupy
up to three consecutive slots from a ship or five from shore. A
sender needing two adjacent slots cannot join two isolated gaps.

How many ships will fit?
~~~~~~~~~~~~~~~~~~~~~~~~~

.. admonition:: Demand from a fleet reporting every ten seconds

   Take 100 ships, each sending one single-slot report every ten seconds.
   Together they need 600 slots per minute. Shared evenly between AIS 1
   and AIS 2, that is 300 of the 2,250 slots per channel, about 13%.
   At 750 ships the same calculation consumes both grids completely.

Would ship 751 necessarily fail? Two groups far enough apart can
reuse a slot without disturbing each other's local receivers. A
high receiver with both groups in view might then hear a collision.
Conversely, even the smaller fleet can have overlaps. This calculation
counts demand for a fixed cadence. Real schedules include other
messages, changing reporting rates and stations with different
knowledge of occupied slots.

Who chooses the next slot?
~~~~~~~~~~~~~~~~~~~~~~~~~~~

Read the four access methods as answers to four different requests.
There is no harbour-wide booking office. Each listener keeps its
own map of the slots it believes other stations will use.

* **I report regularly.** With self-organizing TDMA (SOTDMA), a
  station builds a local map, chooses opportunities near its nominal
  times and announces future use in its reports. The autonomous
  examples start with a minute of listening.
* **I have an unscheduled message.** With random access TDMA
  (RATDMA), the sender draws from the candidates in its local map.
  Two stations can draw the same slot.
* **I know I will need an extra transmission.** Incremental TDMA
  (ITDMA) lets a station announce a future burst by giving a slot
  offset in an earlier report. A listener can therefore avoid that
  slot even if it is silent now.
* **I need a repeating block for a shore service.** With fixed access
  TDMA (FATDMA), a base station can advertise the allocation in a
  Message 20. Stations that decode it can plan around the block.

.. figure:: maritime/ais-tdma-slots.svg
   :width: 100%
   :alt: Diagram of the 2,250-slot AIS minute frame comparing SOTDMA, RATDMA, ITDMA, and FATDMA access schemes.

   In the third row, count forward from the announcing report.
   An offset of 28 slots means 28 × 60 / 2,250 ≈ 0.747 s. The slots
   in between are still available for independent use.

Why two good clocks can still give a collision
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Ships A and B can both reach shore, but cannot hear one another.
These ships are **hidden terminals**. Both clocks agree that the next
slot is 104 on AIS 1. A has announced its plan to use it. Shore
heard the announcement. What did B hear?

.. figure:: maritime/slots-at-shore.svg
   :width: 100%
   :alt: On one channel A plans to use slot 104. B sees no reservation there and also selects it. Both bursts reach shore in slot 104.

   Read down the highlighted column. First inspect the two plans,
   then the signals that actually arrive. If one signal arrives
   much stronger than the other, shore might still decode it.

B acts on a gap in its own map. The overlap at shore tells us that
two signals arrived together. To find out why, inspect what B had
decoded before choosing. A headland could separate the ships in the
real world. In a simulation, check the propagation model before
assuming that a headland drawn on a chart blocks radio waves.

Try the :doc:`satellite AIS experiment </showcases/ais/space/doc/index>`.
The large footprint of a satellite puts many more simultaneous users
in view. Compare the reports available to the two coast stations
together with those decoded in orbit.

Why are ten-second reports sometimes closer together?
-----------------------------------------------------

The reporting interval sets a rhythm. Ships need some freedom to
avoid slots that their neighbours already use. The **nominal slot**
is the centre of a selection window. The **chosen slot** is the
one in that window where the radio actually starts.

Consider autonomous Class A entry on two channels. For this example,
number slots from the end of the listening minute. At 2,250 slots per
minute, a ten-second reporting interval gives a **nominal increment**
of 375 slots. If the first nominal slot is 100, the second is 475.
Ten percent of 375 is 37.5, so the first window includes whole slots
63 through 137. The second includes 438 through 512.

.. figure:: maritime/ais-entry.svg
   :width: 100%
   :alt: The windows have centres 100 and 475 on alternating channels. Choosing slots 130 and 460 gives a separation of 330 slots.

   The centres stay ten seconds apart. Choosing late in the first
   window and early in the second gives 330 slots, or **8.8 s**,
   between transmissions. These choices illustrate the arithmetic.

If you centred the second window 375 slots after the first actual
transmission, you would put it at 505. That would carry a local
scheduling adjustment into the next nominal time. Preserve the
nominal start when reconstructing the plan from a trace.

AIS modelling in ARDORA
-----------------------

ARDORA implements a subset of ITU-R M.1371-6 framing, access
procedures and payload encoding. Its packet-level scalar radio
represents received power in the listening band. Two listeners can
make different decisions about one transmission because they hear
different combinations of signals.

A harbour with three transponders
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``examples/ais/omnetpp.ini``, ``MixedFleet`` inherits the ship
positions from ``LocalHarbor``. The following three lines select
the access methods. Identify the ship that must find an opportunity
by listening for carrier activity.

.. code-block:: ini

   *.ship[0].profile = "classA"
   *.ship[1].profile = "classBSo"
   *.ship[2].profile = "classBCs"

Start the network and watch the ship that listens before sending,
``ship[2]``. Which event would convince you that the coast station
knows its position?

.. code-block:: sh

   cd examples/ais
   ardora --release -u Qtenv -c MixedFleet -r 0

Watch the first minute. The shore transmitter starts at 10 s.
The vessels are listening while they learn about other stations.
In run 0, ``ship[1]`` starts transmitting at 60.080 s, ``ship[2]``
at 60.269 s and ``ship[0]`` at 61.013 s. Pause just as the last of
these starts. Can shore have decoded the whole report yet?

To follow the same vessel across logs, record both its name in the
simulation and its **Maritime Mobile Service Identity** (MMSI).
The nine-digit MMSI travels in the message. The module index stays
in the simulator. Here ``ship[0]`` sends as ``244001001``. A fleet
with a different ordering could put that identity at a different
index.

Find three components in the network description.

* :ned:`AisVessel` models a shipboard transponder. Its profile parameter
  selects **Class A** (``classA``), **Class B self-organizing TDMA**
  (``classBSo``), or **Class B carrier-sense TDMA** (``classBCs``, which
  listens briefly before transmitting in free slots without reserving future
  ones). Give each vessel a unique MMSI and a mobility module.
* :ned:`AisShoreStation` models a coastal shore station capable of emitting UTC
  time reports, shore commands, and FATDMA slot reservations.
* :ned:`AisRadioMedium` connects all stations over a shared VHF medium
  anchored to a geographic coordinate system so latitude, longitude, course,
  and antenna heights map accurately to radio geometry.

.. figure:: maritime/ais.webp
   :width: 85%
   :alt: The LowLoad Qtenv canvas shows 101 vessels around the shore station.

   The ``LowLoad`` topology in ``showcases/ais/trafficdensity`` places one
   Class B self-organizing vessel among 100 Class A ships around a shore
   station. Because channel occupancy is local to each receiver, a slot that
   looks idle to one vessel can already be busy at shore.

Measuring the first two transmissions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Now change how the Class A station enters the network. In
``examples/ais/omnetpp.ini``, the vessel in ``MixedFleet`` is
``ship[0]``. Add the following setting under ``[Config MixedFleet]``
or pass it on the command line as shown below.

.. code-block:: ini

   *.ship[0].mac.randomizeEntryNominalStart = true

With the default value of ``false`` the first nominal start is fixed.
With ``true`` it can fall up to 375 slots after the listening minute
in this example. The chosen slot can fall later still. The station
can only choose among slots still ahead of it. Assigned transmissions
follow their own scheduling rules.

From ``examples/ais``, record both runs.

.. code-block:: sh

   results=$(mktemp -d)
   for entry in false true; do
       ardora --release -u Cmdenv -c MixedFleet -r 0 \
           "--*.ship[0].mac.randomizeEntryNominalStart=$entry" \
           --result-dir="$results/$entry"
   done

Look for the first two transmissions in
``ship[0].radio.transmitter``, using ``transmissionState:vector``.
In run 0 the starts move from **61.013 and 71.227 s** to **70.187
and 80.427 s**. These are actual transmissions in one seeded run.
The two gaps are about 10.21 and 10.24 s. The nominal reporting
interval is still ten seconds.

Schedule reports, shore commands, and binary broadcasts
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

For a single vessel, the station uses the channel (AIS 1 or AIS 2) on
which it last heard that vessel. For two vessels, it uses their common
channel or the channel of the only vessel it heard. The station falls back
to the configured channel for broadcasts, for targets it has never heard
and for pairs last heard on different channels.

A shore station can send a Message 15 interrogation using the same XML
interface. Payload ``3c004b59103a2ca3a52028`` asks vessel 244001001
for Message 18 at an offset of 40 slots. The response uses the poll
channel. An offset of zero lets the station select an opportunity.
The Class B CS profile retries once after 30 seconds if all candidates
were busy. The tested Class B profiles supply both parts of Message 24.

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

The sender waits at least four seconds
between attempts and allows three retries, except on Class B SO.
The retry count is fixed. Mobile applications cannot initiate a Message 15
through this socket.

Applications hosted on direct-UTC Class A, Class B SO, and shore stations can
send **Message 8 binary broadcasts** and **Message 14 safety broadcasts**
through an ``AisSocket``. For example, ``broadcastSafety("TEST")`` submits
four AIS six-bit characters. The request ID links the call to
``broadcastCompleted``. A successful result confirms local transmission.
A receiving application gets the text through ``safetyBroadcastReceived``.

* A mobile station normally uses **RATDMA**. It chooses up to three
  consecutive slots. The MAC setting ``preferReservedBroadcastAccess``
  defaults to ``false``.
* Set ``preferReservedBroadcastAccess = true`` to use a reservation.
  A mobile station can announce a later **ITDMA** burst in a suitable
  position report. A shore station can use a **FATDMA** block it has
  already advertised, with up to five consecutive slots.
* On a Class B carrier-sense vessel, set ``mac.receiveBinaryBroadcasts = true``
  to deliver single-slot binary broadcasts to applications. This is off
  by default. A bound application can receive single-slot safety broadcasts
  with either setting.

To attach a binary broadcast producer to an existing station, set
``hasApp = true``, choose :ned:`AisBinaryBroadcastApp` for ``app.typename``, and
configure a ``sendTime`` after the 60 s network-entry interval along with an
``applicationData`` payload string. In ``examples/ais``:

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
also submits two kinds of AIS report.

* **Weather and water level** travel in Message 8. The identifiers
  DAC 1 and FI 31 tell the ship how to read the next 38 bytes.
  At 235 s the station repeats an earlier zero level. The ship
  keeps −35 cm because its measurement time is later.
* **Aid status** travels in Message 21. A fixed station calls
  ``broadcastAid`` with the mark's identity and 234 body bits.
  The MAC adds the common 38-bit header. In ``aidReceived``, inspect
  the UTC second before interpreting the off-position flag. The
  entrance buoy reports 60 (unknown), then 59 (usable).

Try ``MissedCancellation``. When the mark returns, its next position
report changes the aid display. The separate navigational warning
remains active until the ship receives its cancellation.

Choose a receiver model and interpret a vessel track
----------------------------------------------------

Once ships and shore stations are scheduling reports on air, two questions
determine what appears on a shore display: *which arriving bursts decode
cleanly*, and *how the shore tracker bridges the gaps between them*?

Packet-level reception models
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Each AIS receive channel has its own scalar listening band. The simulator
models RF timing, co-channel interference, and signal power at the **packet
level**, abstracting away raw GMSK baseband waveforms, antenna desensitization,
and adjacent-channel leakage.

Two packet-level reception models are available:

1. **Threshold reception (default):** Decides frame success deterministically
   from received signal power and SNIR thresholds.
2. **Calibrated packet-level GMSK error model:** Evaluates packet survival
   probabilistically from the SNIR profile across the frame, distinguishing
   early interference during the training/synchronization sequence from late
   interference in the payload.

To compare the two receivers side by side, run ``WeakLink`` in
``showcases/ais/phy``: run 0 configures the monitor radio with
``receptionModel = "threshold"``, whereas run 1 selects ``"gmsk"``. Under the
supplied weak-link geometry, the GMSK model decodes 41 of 48 reports. Use
``TrainingOverlap`` and ``LateOverlap`` in the
:doc:`AIS reception showcase </showcases/ais/phy/doc/index>` to see how the
timing of an interfering burst within a 26.67 ms slot changes decoding
survival. Even with ``gmsk`` enabled, the model remains packet-level and does
not generate baseband waveform samples.

.. figure:: maritime/ais-tracking-extrapolation.svg
   :width: 100%
   :alt: True ship curved trajectory compared with discrete decoded AIS reports, constant-velocity extrapolation, and tracking error during an outage.

   How a shore tracker reconstructs vessel motion from discrete AIS snapshots.
   Between decoded reports, constant-velocity extrapolation projects the last
   valid position along its reported speed and course; if the ship turns during
   an outage or collision gap, tracking error grows until a fresh valid report
   arrives.

Shore vessel tracking and extrapolation
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Set ``enableTracker = true`` to keep a track for each remote MMSI.
Suppose a valid fix arrives at 10 s and the position in the report
at 20 s is marked unavailable. At 25 s the station last heard from
the ship five seconds ago, but its last usable position is already
15 seconds old. The tracker ages those observations separately.

With ``predictionMode = "constantVelocity"``, take the last valid
position at time :math:`t_0`. Form the velocity vector from the
reported speed and course over ground. Up to the prediction horizon
the tracker projects that position forward by

.. math::

   \hat{\mathbf{p}}(t) = \mathbf{p}(t_0) + \mathbf{v}(t_0)\,(t - t_0)

The ``TrackedOpposingTraffic`` showcase visualizes both the shore station's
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
   :alt: Harbor scenario showing Class A, Class B-SO, and Class B-CS vessels on AIS 1 and AIS 2, an opposing hidden-terminal vessel, and two coastal shore stations with overlapping reception coverage.

   Pick one vessel in the overlap between the coast stations. If only
   one station decodes its report, the two stations can disagree about
   both its position and its next transmission slot.

To record receiver-local observations cleanly without intrusive logging, place
an :ned:`AisMeasurementObserver` module beside the stations in your network.
Its ``sources`` and ``receivers`` expressions match sibling module names:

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
  It uses ``!AIVDO`` for messages the station itself submits to the MAC.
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

   Follow a report to the chart in the upper panel. The ship
   keeps sailing on its original course. In the lower panel the
   controller can respond to the same report with a new heading.

**Display a report on a chart.** In ``examples/aisnmea``, start a
local UDP listener on port ``40001`` before launching ``LoopbackNmea``.
Compare the sentences from ``AisNmeaLive`` with the file ``nmea.txt``.
A single multi-slot binary broadcast can span several NMEA sentences.
Count complete reports when comparing the two outputs.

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

Return to the two coast stations. In the :doc:`AIS showcases
</showcases/ais/index>`, line up the ship’s slot with the overlap trace at
each receiver. Then replay the reports the controller actually saw. For a
ship that also sends non-safety data over coastal or satellite VHF
channels, continue with :doc:`ch-vdes`.

.. tip::

   If a track looks stale, compare the ship's slot log with the coast
   station's decoded report count. A second ship outside the sender's
   range may have transmitted at the same time and interfered at the
   receiver. If the report decoded successfully, check the track-age scalars.
