.. _janus-acoustic-signalling-and-channel-access:

24. JANUS and underwater interoperability
=========================================

.. image:: ../chapter-art/users-guide/ch-janus.webp
   :class: chapter-art
   :width: 100%
   :alt: An autonomous underwater vehicle sends a short acoustic alert to a receiver hanging beneath a buoy.

Two devices can agree on when to transmit and still fail to
understand each other. **JANUS** gives them a common underwater
acoustic signalling format for discovery and short messages.

Suppose a vehicle has an alert for a buoy whose usual modem it cannot use,
but both support JANUS. The buoy is 150 m away, a tenth of a second of
sound travel at 1,500 m/s. In ARDORA's first exchange the complete alert
arrives 3.4 s after the start of the run. Most of the delay comes before
the vehicle begins transmitting.

This chapter separates listening, airtime and propagation, then uses the
JANUS baseline format in NATO ANEP-87 (Edition A, Version 2) to explain
the frame duration and two ways to announce future channel use.

How the receiver finds the signal
---------------------------------

The Band A example uses frequency-hopped binary frequency shift
keying (FH-BFSK) between 9.44 and 13.6 kHz.

**Binary frequency shift keying** represents a binary choice by transmitting
one of two frequencies. The receiver distinguishes the tones.
With hopping, the pair of candidate frequencies changes according
to a sequence known to both ends. A persistent narrowband interferer
may then affect only some of the symbols. The preamble helps the
listener find the start of the sequence. A packet simulation can
represent the resulting duration and chance of failure without
generating each tone.

Think back to the shared ship radio. There, a transmission could
be scheduled yet still have to wait for the equipment. Here, a
hydrophone can hear quiet water while the access rules tell the
sender to wait for an announced repeat. Separate the measured
energy from what the receiver has learned about future use.

Why do eight bytes take 1.1 seconds?
--------------------------------------

Count what the receiver needs to hear. A **chip** is one timed
signalling interval. In the Band A example the bandwidth of 4,160 Hz
is divided into 26 frequency slots, each 160 Hz wide. The baseline
chip lasts 1/160 s, or **6.25 ms**. A tone pair offers two choices
per chip. Hopping selects which pair to use next.

1. The preamble gives the receiver a known pattern to search for.
   Its 32 chips take **200 ms**.
2. The baseline contains 56 bits of fields and an 8-bit cyclic
   redundancy check (CRC). The ANEP-87 encoder adds eight zeros
   and produces two coded bits per input bit. That gives
   2 × (64 + 8) = 144 coded bits. Interleaving rearranges them so
   that a short disturbance can affect separated positions at the
   decoder. The 144 chips take **900 ms**.

.. figure:: maritime/janus-timeline.svg
   :width: 670px
   :alt: Of the 64 logical bits, 22 are control and identification, 34 application data and 8 CRC. An eight-bit schedule reduces the observation to 26 bits. The preamble and encoded block occupy 176 chips.

   The upper two rows count logical bits. Compare their right edges.
   The eight bits marked “Plan” announce the schedule and leave
   eight fewer bits for the observation. The bottom row measures
   time on the channel. Both packets take the same time.

This gives 176 chips or **1.100 s** before adding any optional wake-up
tones or extra data (called *cargo*). At most 34 bits in the baseline
are application data. A scheduled observation here gets 26 bits, or
about **24 useful bits per second** during transmission. A long wait
for access reduces the rate seen by the application further.

Reserving time on the channel
-----------------------------

An announcement is information decoded from a frame, rather than a
measurement that the water is currently busy. A device that misses the
announcement cannot rely on its contents. ANEP-87 gives the receiver
two different instructions. An Annex B
**reservation** protects an interval starting at the end of the
baseline. An Annex C **repeat** points to one later frame, measured
from the start of the baseline. The intervening water can be quiet
and available for other traffic.

.. admonition:: A repeat nine seconds later

   The first preamble starts at 2.2 s. The baseline ends at 3.3 s.
   For a nine-second repeat the second preamble starts at **11.2 s**.
   Counting from the end of the first frame would put it at 12.3 s,
   a complete frame late. Sound travelling at 1,500 m/s takes
   100 ms to reach a stationary buoy 150 m away. The buoy hears
   the two preambles start at **2.3 s** and **11.3 s**.

.. figure:: maritime/repeat-reference.svg
   :width: 100%
   :alt: A frame from 2.2 to 3.3 s announces a repeat starting at 11.2 s, nine seconds after the first start.

   Use the sender’s clock. The 1.1 s frame is part of the nine-second interval.
   The announcement leaves 7.9 s between frames. The buoy sees the same spacing
   when both travel times are equal.

JANUS modelling in ARDORA
-------------------------

ARDORA uses packet version 4. In ANEP-87 Edition A Version 2, Table I
gives the packet layout and §2.1 describes the coding. Each transmission carries
the ordered frequency slots alongside the logical packet. This lets you
inspect the code and hopping sequence without generating audio samples.

.. figure:: maritime/janus-scenario.svg
   :width: 100%
   :align: center
   :alt: Two JANUS scenarios side by side: PointToPoint and SingleRepeat across a 150 m path with 0.100 s flight and 1.100 s frame duration, and SimultaneousStart with two outer senders colliding at a central listener.

   On the left, the devices are 150 m apart. The sender can reserve a
   single repeat 9 s later. On the right, two devices transmit at once and
   their signals collide at the central listener.

Following the first alert
~~~~~~~~~~~~~~~~~~~~~~~~~

From the ARDORA root, open ``PointToPoint`` in Qtenv. Watch the radios
on ``node[0]`` and ``node[1]``. When can the receiving application use
the message?

.. code-block:: sh

   cd examples/janus
   ardora --release -u Qtenv -c PointToPoint -r 0

1. **2.200 s** — After listening, ``node[0]`` starts sending the frame.
2. **2.300 s** — The first bit reaches ``node[1]``. Sound takes 0.100 s
   to travel 150 m at 1,500 m/s.
3. **3.400 s** — The last bit arrives. The receiver can now check the
   frame and pass it to the application.

The frame takes 1.100 s to transmit. The receiver spends the same
1.100 s receiving it, starting 0.100 s later. These intervals overlap.
Adding both durations would count the frame twice.

:ned:`JanusNode` combines an application, a first-in, first-out queue,
a half-duplex :ned:`JanusRadio` and a mobility model. The radio can
transmit or receive at a given instant. :ned:`AcousticRadioMedium`
models straight-line travel, spreading, absorption, noise and interference.

The channel and receiver models serve the same roles introduced in
:doc:`Chapter 17 <ch-acoustic>`. The medium describes arriving signals, while the
receiver decides whether a frame is successfully received.

The default receiver checks sensitivity, selects a reception to
attempt and tests the minimum signal-to-noise-and-interference
ratio (SNIR) over the frame. It can tell us what happens when two
packets overlap. It cannot tell us which individual hops an
interferer corrupted or how a waveform decoder would recover them.

What wakes the receiver?
~~~~~~~~~~~~~~~~~~~~~~~~~

A low-power detector could listen for a simple signal while the
decoder sleeps. This raises two questions. What signal warns the
receiver, and how long must the decoder stay awake? Keep the following
three events separate.

* The **preamble** starts every baseline, including those in the point-to-point example.
* An optional **wake-up prefix** can precede a reservation. With
  ``reservationWakeTones = true`` on the sending MAC, three contiguous
  25 ms bursts at 9,440, 11,520 and 13,600 Hz end 400 ms before the
  preamble. Each burst occupies one modeled 160 Hz bin. The sender
  stays unavailable through the gap. This models timing and energy.
  The option defaults to false and does not add tones to ordinary
  packets or repeat announcements.
* The :doc:`wake experiment </showcases/janus/doc/wake>` uses an
  entire **marker packet** and a separate detection model. A receiver
  can wake correctly yet go back to sleep before the data arrive.

Try ``ChatWake`` in ``examples/janus/environmental.ini``. The receiving MAC
sets ``experimentWakeReceiver = true`` and ``wakeDetectorMode = "tones"``.
Each tone must reach ``wakeToneMinPower`` throughout its arrival. When the
third tone ends, the decoder has 400 ms to start. At the configured 250 ms
it has 150 ms to spare. Increase ``decoderStartup`` to 500 ms and it misses
the preamble even after a successful detection. The radio remains available
to measure energy while the decoder sleeps.

The configured power refers to the path-loss reference distance.
Predicting a real modem's range requires separate calibration.

.. figure:: maritime/janus.webp
   :width: 90%
   :alt: Two outer transmitters send to a listener in the middle.

   Both senders found quiet water before starting at 2.2 s in
   ``SimultaneousStart``. At 2.3 s both wavefronts reach the listener.
   Follow the attempted reception to 3.4 s. Neither packet reaches
   the application.

Distinguish measured energy from logical reservations
-----------------------------------------------------

A sender with a packet ready listens before it transmits. The initial
2.2 s spans 22 windows of 100 ms. For each window the MAC compares
mean in-band power with its estimate of background power. With fixed
sensing, a window is busy if the ratio exceeds
:math:`10^{3/10}\approx 1.995`. For a 1 pW background, 2 pW just
crosses the threshold. This test answers whether the water sounds
busy. It says nothing about which packet a receiver can decode.

The sender also remembers intervals announced by packets it decoded.
Read the two signals for the **same window**. A sample is timestamped
at the end of its window.

.. list-table:: Diagnosing a JANUS MAC deferral in one 100 ms window
   :header-rows: 1
   :widths: 18 18 64

   * - ``energyBusy``
     - ``accessBusy``
     - What is happening in the water and inside the MAC
   * - ``false``
     - ``false``
     - Neither test blocks this window. A guard or backoff may still delay departure.
   * - ``true``
     - ``true``
     - The average power crossed the threshold. A valid packet is unnecessary.
   * - ``false``
     - ``true``
     - Power stayed below or at the limit. The window overlaps an announced interval.

A fixed threshold is useful when you know the integrated background
power in the listening band. Set that value on :ned:`JanusMac`.
If the noise floor can change, try ``backgroundEstimationMode = "adaptive"``.
While access is pending, the MAC gathers 22 consecutive 100 ms
windows for the initial estimate. Later eligible windows change it
faster during idle periods than during busy ones. Plot
``backgroundEstimate`` in ``AdaptiveBackground`` to see how it
settles under steady synthetic noise.

Repeat chains and emergency preemption
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Run ``SingleRepeat`` in ``examples/janus``. The application queues
a pair with ``announceSingleRepeat``. The sender's
``singleRepeatService`` uses fixed sensing and repeat index 2,
which means 9 s. The first transmission starts at 2.2 s. The second
starts at 11.2 s. A busy channel at the decision or a missing matching
follow-up costs the sender that one opportunity. An eligible emergency
packet at the head of the queue can cancel the repeat when the radio
is available. A packet behind another still waits its turn.

In ``RepeatChain``, ``repeatIntervalIndex = 3`` selects 12 s and
``repeatCount = 2`` asks for two follow-ups. The middle packet keeps
the schedule flag set, so the buoy learns about the third packet only
when it decodes the second. With adaptive sensing the sender builds a
fresh estimate before each appointment. If the second packet misses its
slot, the third loses its announcement and the chain ends.

Follow the :doc:`repeat at the buoy </showcases/janus/doc/scheduling>`
to place the expected interval on the **receiver's** clock. Then
compare the two :doc:`contending senders </showcases/janus/doc/contention>`
to see busy windows in a trace. A receive-only buoy has no pending
transmission and can receive a packet without taking any access samples.

Ask an offshore station for a profile
-------------------------------------

From ``examples/janus`` run
``ardora --release -u Cmdenv -f environmental.ini -c Bathy -r 0``.
At 2.2 s the requester sends a JANUS baseline packet. The label
**008-50** identifies class user ID 8 and application type 50.
After 1.1 s on air and 0.1 s of travel, the station records
``environmentalSelection``. The value 8 requests a bathythermal
profile, showing how temperature varies with depth. Run ``Velo``
for the sound speed profile (flag 1). In ``Both`` the two flags
combine to give 8 + 1 = 9. The station reports the choice
and stays silent. There is no profile upload.

Set ``environmentalRole`` to ``"requester"`` or ``"station"`` on the
application. At least one of ``requestBathy`` and ``requestVelo`` must
be true for a requester. The receiver records other request flags in
``unsupportedSelection``. A corrupted baseline never reaches this step.

To receive the measurements, run ``Observations`` from the same file.
The station sets ``environmentalResponseEnabled = true``, and both MACs
enable ``enableChatCargo``. The reply carries one temperature and one sound
speed, each paired with its own depth. The requester records
``environmentalResponse`` with value 9 after both pairs arrive.

The reply uses ARDORA's **ARDORA-ENV1** text convention inside a class 11,
application 2 Generic Text Chat frame. It represents individual observations.
The request supplies no transaction identifier, so use one outstanding
request per station pair. Set the station's ``chatDestinationId`` to the
requester's ``chatStationId``. For ordinary conversation, enable ``sendChat``
on the sending application and set ``chatText`` to 1–478 ASCII characters.
The application pads the text and chooses the first reservation long
enough for the coded cargo.

Choose a reception model
------------------------

The default threshold receiver tests the entire band. To explore how
hopping changes the effect of interference, set
``radio.receiver.chipDecoding = true``. A narrow pulse can erase one
chip while leaving the next intact. The receiver requires all 32
preamble chips and uses a Viterbi decoder to find the unique best path
through each coded block. If only the cargo fails, the MAC retains the
reservation and withholds the text. It learns the schedule when reception
ends, counting reserved time from the end of the baseline.

Set ``radio.band`` to ``"A"``, ``"B"``, ``"C"``, ``"D"`` or ``"E"`` at both
nodes. For example, Band E divides 6500 Hz into 26 slots of 250 Hz each,
so 176 chips occupy 704 ms. Set ``radio.chipMultiplier = 2`` to double
that airtime while keeping the original sensing windows and wake tones.
Allow the medium cache to retain the longest frame. The chat and
environmental examples use Band A.

To sample packet losses, pair :ned:`JanusPerNode` with
:ned:`AcousticPerMedium`. Supply a baseline profile and a packet error
rate (PER) table. The receiver uses both the 0.2 s preamble and the
0.9 s encoded data phase to make one decision for the whole frame.

See :doc:`Chapter 17 <ch-acoustic>` for the trade-offs between threshold and PER
receivers. The :doc:`JANUS showcases </showcases/janus/index>` vary
sound speed, contention, movement and scheduling.

Exercises and sources
---------------------

1. At 6.25 ms per chip, 32 preamble chips and 144 encoded chips take
   0.200 s and 0.900 s. Together they occupy 1.100 s. Extra wake tones
   or cargo add time and are not included.
2. A baseline starts at 2.2 s and announces a repeat nine seconds later.
   The second preamble starts at 11.2 s, measured from the first start.
   At a stationary receiver 150 m away, it starts at 11.3 s.
3. Run both ``PointToPoint`` and ``SimultaneousStart`` in
   ``showcases/janus``. The showcase imports the first configuration
   from ``examples/janus`` and adds the second. Follow reception at
   ``node[1]`` in the first run and ``node[2]`` in the second.
   Both listeners detect energy at 2.3 s. At 3.4 s only
   ``node[1]`` in ``PointToPoint`` delivers a packet to its application.
   In ``SimultaneousStart`` both signals reach ``node[2]`` together
   at equal power. Even without noise, their ratio is 0 dB, below
   the configured 3 dB threshold.

ARDORA models the baseline from NATO ANEP-87 Edition A Version 2 at
packet level. The :doc:`JANUS showcases </showcases/janus/index>` document
its scenarios and limits. Continue with :doc:`Chapter 25 <architectures>` to choose
how the information reaches a surface station.
