Maritime AIS
============

Two coast stations listen to the same ship. One updates its track and
the other still shows the ship's previous position. To explain the
difference, follow one report from the ship's time slot to each receiver.

Ships use the Automatic Identification System (AIS) to broadcast their
identity, position, course and speed over very high frequency (VHF) radio.
ARDORA models a subset of ITU-R M.1371-6 framing, time division multiple access (TDMA)
and payload encoding. Its packet-level scalar radio model lets you
compare interference and reception at each station.

.. figure:: maritime/ais-harbor-scenario.svg
   :width: 100%
   :align: center
   :alt: Harbor scenario showing Class A, Class B-SO, and Class B-CS vessels on AIS 1 and AIS 2, an opposing hidden-terminal vessel, and two coastal shore stations with overlapping reception coverage.

   Pick one vessel in the overlap between the coast stations. If only
   one station decodes its report, the two stations can disagree about
   both its position and its next transmission slot.

What does the report tell you?
------------------------------

Imagine looking down on a ferry crossing a tidal stream. Its bow points
north but its track runs northeast as the current carries it sideways.
**Heading** tells you where the bow points. **Course over ground** tells
you the direction in which the position changes. Use course and speed
over ground to extrapolate a track on a chart.

Marine speeds often appear in **knots**, or nautical miles per hour.
At 10 knots the ferry covers 10 × 1,852 / 3,600 ≈ 5.14 m each second.
If the last report is 30 s old, the ferry could have moved about 154 m
at that speed. That is the distance travelled. The error of a prediction
depends on how much the ferry changed speed or turned.

AIS is cooperative. A receiver learns what another station reports.
A silent stretch on the chart could mean a missed broadcast. It takes
a separate observation to establish that the ship left the area.
The `US Coast Guard introduction to AIS
<https://navcen.uscg.gov/how-ais-works>`_ describes the navigation
instruments that supply the reports on a real ship.

Which equipment is on board?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Think of a **transponder** as the ship's automatic reporting station.
A Class A station sends regular position reports. The Class B stations
in the examples use one of two access methods. A Class B SO station
plans its slots with its neighbours in mind. A Class B CS station
listens for a clear opportunity before sending. These labels describe
the equipment and its access rules. The same hull can appear in
different runs with different equipment.

How AIS organizes time and channels
-----------------------------------

How can ships share a channel without a central scheduler? Each ship
uses a clock synchronized to Coordinated Universal Time (UTC) to
identify transmission slots. Terrestrial AIS
operates on two dedicated 25 kHz VHF channels—**AIS 1** (161.975 MHz) and
**AIS 2** (162.025 MHz)—using Gaussian Minimum Shift Keying (GMSK) at
9,600 bit/s. Each channel has **2,250 slots per UTC minute**. Dividing the minute
by the number of slots gives the duration of one slot.

.. math::

   T_{\text{slot}} = \frac{60\text{ s}}{2{,}250} \approx 26.667\text{ ms}

That interval spans 256 bit periods at 9,600 bit/s. Only part of it
carries the report. The transmitter needs time to ramp up, the receiver
needs a training sequence and frame boundaries, and the burst includes
a checksum and a guard interval. A routine position report fits in
one slot. Multi-slot binary
messages occupy up to three contiguous slots from a ship or up to five
contiguous slots from a shore base station. Crucially, because a multi-slot
burst must be **contiguous**, a vessel needing two adjacent slots cannot piece
together two isolated free gaps.

To coordinate access across dozens or hundreds of moving vessels, ITU-R M.1371
defines four complementary TDMA access schemes (plus a simpler carrier-sense
mode for small Class B craft):

* **SOTDMA (Self-Organizing TDMA):** Used by Class A transponders and Class B
  SO vessels for periodic position reports. Every station listens for a full
  60-second initialization minute to build a local map of occupied slots, then
  selects free slots and embeds reservation pointers inside its own position
  reports so neighboring stations avoid those slots in upcoming frames.
* **RATDMA (Random Access TDMA):** Used when a station sends its very first
  transmission or a spontaneous unscheduled message (such as a binary
  broadcast of up to three slots). The station picks randomly from candidate
  slots that appear free in its local map.
* **ITDMA (Incremental TDMA):** Allows a mobile station to announce an upcoming
  transmission (for instance, a binary broadcast) by placing a relative slot
  offset inside a scheduled position report. Listening stations mark the
  announced future slot busy before the data burst arrives.
* **FATDMA (Fixed Access TDMA):** Used by shore base stations to advertise
  repeating reserved slot blocks (via Message 20), protecting shore schedules
  and up to five-slot broadcasts from mobile contention.

.. figure:: maritime/ais-tdma-slots.svg
   :width: 100%
   :alt: Diagram of the 2,250-slot AIS minute frame comparing SOTDMA, RATDMA, ITDMA, and FATDMA access schemes.

   Anatomy of an AIS UTC minute and the four TDMA access schemes. Each station
   maintains its own *local* slot map based on frames it actually decoded; a
   missed announcement means two stations can disagree on whether a future slot
   is free.

Try reading the diagram from a third ship's perspective. A headland
separates ships A and B, yet the coast station can hear both. A announces
a future slot. B misses the announcement and selects the same slot.
Their bursts can now overlap at the coast station even with perfectly
synchronized clocks. These ships are **hidden terminals**. This example
explains the geometry. To reproduce it in a model, verify which receivers
actually hear each sender before inferring any obstruction from a map.

Set up a harbor
---------------

Start with ``MixedFleet`` in ``examples/ais``. Pick one vessel
and one coast station before starting the clock. Which event would
convince you that the station knows the vessel's position?

.. code-block:: sh

   cd examples/ais
   ardora --release -u Qtenv -c MixedFleet -r 0

Let the simulation run past **60 s**. During the first minute, the vessels
silently listen to populate their local SOTDMA slot maps; you will see shore
station traffic during that interval even though no ship has transmitted its
own position report yet.

Every transmitting station carries two distinct identifiers: its **Maritime
Mobile Service Identity (MMSI)** (the 9-digit maritime radio identifier carried
inside AIS payloads) and its OMNeT++ **module index** (such as ``ship[0]``).
Record both when comparing runs that vary fleet size so that individual ships
remain unambiguously traceable.

ARDORA provides three core NED building blocks for assembling an AIS network:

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

To exercise random entry timing, set
``*.ship.mac.randomizeEntryNominalStart = true``. In this example
the first nominal start may fall up to 375 slots after listening.
The station can only choose among slots still ahead of it. The
default is false to preserve existing seeded schedules. Assigned
transmissions follow their own scheduling rules.

Schedule reports, shore commands, and binary broadcasts
-------------------------------------------------------

Beyond periodic position reports, the ``examples/ais`` configurations exercise
shore-to-ship commands and application-layer binary broadcasts (AIS Message 8).

Read the message number as a description of the job. A Message 15
asks a station for information. Message 18 carries a Class B position
report. Message 8 broadcasts application data to listeners. If your
application needs an acknowledgment from a named vessel, start with
an addressed message and trace the reply.

A **shore command** is specified in XML with a simulation timestamp, channel
selector, and an ITU-R M.1371 Annex 7 hexadecimal payload that the base
station wraps in AIS link framing. When addressing a single vessel, the shore
station automatically transmits on the channel (AIS 1 or AIS 2) where it most
recently heard that target. For a dual-target command, shore uses that heard
channel whenever both targets agree or only one has been heard; otherwise—and
for all broadcasts or unheard vessels—it falls back to the configured channel.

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
the corresponding requests. The sender waits at least four seconds
between attempts and allows three retries, except on Class B SO.
The retry count is fixed. Mobile applications cannot initiate a Message 15
through this socket.

Applications hosted on direct-UTC Class A, Class B SO, and shore stations can
send **Message 8 binary broadcasts** through an ``AisSocket``:

* By default, mobile stations use **RATDMA** (supporting up to three contiguous
  slots).
* Setting the MAC parameter ``preferReservedBroadcastAccess = true`` (which
  defaults to ``false``) allows a mobile station to announce an **ITDMA**
  burst inside a suitable scheduled position report, or allows a shore station
  to transmit inside a previously advertised **FATDMA** block (supporting up
  to five contiguous slots).
* Class B carrier-sense vessels do not deliver binary broadcasts to upper
  layers by default, but can opt into single-slot application delivery by
  setting ``mac.receiveBinaryBroadcasts = true``.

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

In ``BinaryBroadcastItdma``, the position report announces an increment of 28
slots. Multiplying by the slot duration gives
28 × 60 / 2,250 ≈ 0.747 s, so the data burst
follows roughly 0.747 s after the announcement. Remember that a local success
status at the sender only confirms handoff to the radio—check for
``Received Message 8`` in the receiving application's log to verify over-the-air
delivery.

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

Setting ``enableTracker = true`` on a station activates an onboard **vessel
tracker** that retains the most recent decoded AIS observation for each remote
MMSI. Importantly, the tracker ages valid positions independently of newer
reports whose position fields are marked unavailable—so an empty position fix
never overwrites a good one. Setting ``predictionMode = "constantVelocity"``
extrapolates each retained track forward along its reported speed over ground
(SOG) and course over ground (COG) up to the configured prediction horizon:

.. math::

   \hat{\mathbf{p}}(t) = \mathbf{p}(t_0) + \mathbf{v}(t_0)\,(t - t_0)

The ``TrackedOpposingTraffic`` showcase visualizes both the shore station's
observed positions and its constant-velocity predictions.

Antenna mast offsets and over-water propagation
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If a ship's VHF mast is offset from its navigation reference point (or mounted
at a specific height above sea level), configure the radio port's
``mobilityModule`` to point to the antenna module's mobility provider. All
three radio chains then inherit the mast geometry for propagation calculations,
while the transponder continues encoding vessel position and motion from its
navigation mobility module.

Why should antenna height affect a short link across open water?
The direct wave and the wave reflected by the sea arrive with different
phases. In a **two-ray model** the receiver adds their complex fields
before computing power. Two equal fields in phase give four times the
power of one. In opposite phase they cancel. Real reflected amplitudes
and phases depend on the surface and angle of incidence.

A flat-sea model isolates that interference. Over longer distances,
Earth curvature can put the other antenna below the horizon. For a
spherical Earth of radius :math:`R`, draw a tangent from an antenna at
height :math:`h`. Pythagoras gives the distance to the tangent point,
:math:`\sqrt{(R+h)^2-R^2} \approx \sqrt{2Rh}`. Add the distances
for both antennas. With heights of 5 m and 20 m and a radius of
6,371 km, the geometric horizon is about 8 + 16 = **24 km**.
This estimate ignores atmospheric refraction and diffraction. Use the
smooth-Earth diffraction model to investigate reception beyond the
geometric horizon. A line on the chart alone cannot predict decoding.

Measure what a station actually knows
-------------------------------------

To record receiver-local observations cleanly without intrusive logging, place
an :ned:`AisMeasurementObserver` module beside the stations in your network.
Its ``sources`` and ``receivers`` expressions match sibling module names:

* Set ``receivers = "shore"`` to restrict recording to a single coastal
  observation point.
* Set ``recordArrivals = true`` to capture *physical* RF arrivals in addition
  to decoded reports.
* Set a positive ``trackerSampleInterval`` to periodically sample the shore
  tracker's estimated positions and ages.

Comparing physical arrivals against decoded reports immediately reveals why a
track went stale: a signal may have physically reached the antenna only to
collide with another ship's burst or fall below receiver sensitivity. Only
decoded reports carrying valid coordinates can refresh a vessel's track.

For an interactive comparison between ground-truth ship motion and the last
usable shore report, see :doc:`/showcases/ais/vesseltracking/doc/index`. For antenna
height and coordinate conventions, see :doc:`/showcases/wireless/maritimepropagation/doc/index`.

Import real tracks and export NMEA 0183 reports
-----------------------------------------------

You can replay a recorded voyage as input, export the reports a station
decodes, or compare the two to find gaps in coverage.

* **Track import:** Use the track preparation utilities in
  ``examples/mobility/maritime/scripts`` together with the imported-fleet
  generator in ``examples/ais`` to replay timestamped ship trajectories. The
  capture importer accepts validated single-sentence position reports from a
  timestamped NMEA file. Keep the generated track bundle intact alongside the
  simulation and consult its scenario manifest to select the proper analysis
  window.
* **NMEA 0183 export:** Run ``ardora --debug -u Cmdenv -c NmeaHarbor`` in
  ``examples/ais`` to write ``shore.nmea``. The recorder formats decoded
  incoming reports as ``!AIVDM`` sentences and the station's own MAC
  submissions as ``!AIVDO`` sentences, automatically omitting unverified bands
  and channels outside AIS 1 and AIS 2. For live UDP output on Linux, see the
  loopback example below.
* **Dataset export and validation:** The analysis exporter in
  ``showcases/ais/analysis`` writes receiver-local observation tables to
  separate CSV files. Reference payload test vectors, external receiver
  comparisons, and offline calibration replays live under
  ``tests/protocol/ais``.

Connect a live chart or closed-loop controller
----------------------------------------------

On Linux, build INET and ARDORA in debug mode. For live UDP output,
enable INET's ``NetworkEmulationSupport`` before building. See
:doc:`/COMPATIBILITY` for details.

The export targets NMEA 0183 version 4.30. The fixtures check the local
sentence format and recorded receiver output. Verification against the
licensed sentence definitions remains open.

.. figure:: maritime/ais-cosim-nmea-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel shows one-way NMEA 0183 export via AisNmeaRecorder to shore.nmea and live UDP port 40001. Bottom panel shows bidirectional closed-loop co-simulation across fixed simulation-time barriers with session.jsonl record and replay.

   Two ways to connect external maritime tools to ARDORA AIS: one-way NMEA 0183
   streaming for live charts (top) and barrier-synchronized closed-loop
   co-simulation with deterministic ``session.jsonl`` replay (bottom).

**Read-only live chart feed (``AisNmeaLive``).** Start a local UDP listener on
port ``40001`` before launching ``LoopbackNmea`` in ``examples/aisnmea``, then
compare the streamed sentences against the recorded ``nmea.txt`` file.
``LoopbackStop`` demonstrates stopping the UDP stream before file recording
completes, while ``LoopbackLoss`` degrades reception so no reports decode,
leaving both outputs empty. Note that a multi-slot binary message spans
multiple NMEA sentences even though it represents a single decoded broadcast.

**Closed-loop co-simulation (``AisCoSimulation``).** When an external vessel
controller or autopilot needs to *react* to decoded AIS reports, use
``examples/aiscosimulation/run_cosimulation.py`` with the
``ClosedLoopOperational`` scenario. The controller and OMNeT++ advance across
fixed simulation-time barriers: the controller supplies vessel motion commands
between barriers and receives decoded AIS observations in return, allowing a
radio reception to trigger a subsequent evasive turn. Record the session and replay it to check whether the
same inputs reproduce the maneuver. To test whether a particular report
caused the turn, compare against a run that withholds that report.

From ``examples/aiscosimulation``, use fresh directories for each run.

.. code-block:: sh

   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir record-output --record session.jsonl
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir replay-output --replay session.jsonl
   python3 run_cosimulation.py --compare record-output replay-output

Explore the :doc:`AIS showcases </showcases/ais/index>` for interactive
chart views, slot occupancy maps, physical-layer overlap traces, and a full
record-and-replay walkthrough. When vessels also need to offload non-safety
data onto coastal or satellite VHF channels, continue with :doc:`ch-vdes`.

.. tip::

   If a track looks stale, compare the ship's slot log with the coast
   station's decoded report count. A second ship outside the sender's
   range may have transmitted at the same time and interfered at the
   receiver. If the report decoded successfully, check the track-age scalars.
