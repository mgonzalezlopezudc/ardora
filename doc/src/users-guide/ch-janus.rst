Underwater acoustic communication and JANUS
===========================================

An underwater vehicle needs to alert a buoy. How long must the channel
stay clear for one short message, and when can another vehicle transmit?

**JANUS** gives devices from different manufacturers a common way to
announce their presence and send alerts. NATO ANEP-87 (Edition A, Version 2)
defines the current JANUS baseline. The example uses frequency-hopped
binary frequency shift keying (FH-BFSK) in Band A, 9.44–13.6 kHz. To predict when the
buoy can act on an alert, start with the duration of a complete frame.

.. figure:: maritime/janus-scenario.svg
   :width: 100%
   :align: center
   :alt: Two JANUS scenarios side by side: PointToPoint and SingleRepeat across a 150 m path with 0.100 s flight and 1.100 s frame duration, and SimultaneousStart with two outer senders colliding at a central listener.

   The two acoustic scenarios used in this chapter: a 150 m point-to-point
   exchange with an optional 9 s single-repeat reservation (left), and two
   simultaneous outer transmitters colliding at a central listener (right).

Think of two vehicles meeting for the first time. They may support
different high-rate modems. A short common signal gives them a way
to exchange an identifier or announce a later transmission before
either knows the other's capabilities.

In binary frequency shift keying a listener distinguishes two tones.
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

How JANUS structures frames and channel access
----------------------------------------------

At the Band A baseline rate, a JANUS packet without wake-up tones or cargo
carries **64 logical bits** (56 bits of fields plus an 8-bit CRC) and
occupies **1.100 s** on the acoustic channel:

* **0.200 s preamble** for detection and synchronization.
* **0.900 s encoded data block** carrying 64 bits including the CRC.

Because underwater sound travels slowly and proprietary traffic may share the
same water, JANUS layers a careful listen-before-talk and reservation protocol
on top of that 1.1 s frame:

1. **Energy sensing in 100 ms windows:** :ned:`JanusMac` averages received
   in-band power over consecutive 100 ms intervals and compares each average
   against a background noise estimate.
2. **2.2 s initial listen:** Before ordinary transmission, a sender listens for
   at least 2.2 seconds (two full baseline frame durations) and applies guard
   time and backoff contention whenever the channel is busy.
3. **Repeat reservations:** A decoded announcement marks a future slot busy.
   The channel can remain available between the announcement and the repeat.

ARDORA sends and accepts **packet version 4** only. ANEP-87 Edition A
Version 2 defines the packet layout in Table I. With scheduling enabled,
Annex B specifies reservation durations and Annex C gives repeat intervals.
The example uses repeat index 2 for a 9 s interval. Index 35 would schedule
the next transmission 720 s later.

.. figure:: maritime/janus-timeline.svg
   :width: 100%
   :alt: NATO JANUS ANEP-87 1.1 s baseline frame anatomy (0.2 s preamble + 0.9 s encoded payload) and single-repeat reservation timeline distinguishing energyBusy from accessBusy.

   Anatomy of a JANUS baseline frame and the single-repeat reservation
   exchange. At the listener, ``energyBusy`` tracks actual acoustic power in
   the water, whereas ``accessBusy`` also protects future intervals reserved by
   decoded repeat announcements.

Start with one reception
------------------------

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

The default receiver checks sensitivity, decides which reception to
attempt and evaluates the minimum signal-to-noise-and-interference
ratio (SNIR) over the frame. Use this model to study packet timing
and contention. It omits individual frequency hops, convolutional coding
and interleaving specified by ANEP-87 Edition A Version 2 §§2.1.3–2.1.6,
extended cargo, multipath fading and Doppler shifts.
A **chip** is one timed signalling interval. The number of chips
and their duration set the frame time in this model. Waveform conformance
is outside the scope of both the threshold and packet error probability
receiver models.

Enable ``*.source.mac.reservationWakeTones = true`` to send the optional
ANEP-87 Edition A Version 2 §2.1.5 prefix before a reservation. In Band A,
three contiguous 25 ms bursts at 9,440, 11,520 and 13,600 Hz end 400 ms
before the baseline preamble. Each burst occupies one modeled 160 Hz bin.
The transmitter stays unavailable during the gap. This option defaults
to false. Ordinary packets and repeat announcements have no prefix.
The model represents acoustic energy and timing. It does not implement a
tone detector. The private experiment's wake marker is a separate packet.

The configured power refers to the path-loss reference distance.
Predicting a real modem's range requires separate calibration.

.. figure:: maritime/janus.webp
   :width: 90%
   :alt: Two outer transmitters send to a listener in the middle.

   ``SimultaneousStart`` in ``showcases/janus`` captured at ``2.3 s``. Both
   outer transmitters began sending at ``2.2 s``; their leading wavefronts
   arrive simultaneously at the central listener at ``2.3 s``, a full 1.1 s
   frame duration before the listener can evaluate the CRC.

Distinguish measured energy from logical reservations
-----------------------------------------------------

Suppose a node defers transmission even though no incoming frame is visible on
the timeline. Read two boolean signals from the same 100 ms observation window
to pinpoint the cause immediately:

.. list-table:: Diagnosing a JANUS MAC deferral in one 100 ms window
   :header-rows: 1
   :widths: 18 18 64

   * - ``energyBusy``
     - ``accessBusy``
     - What is happening in the water and inside the MAC
   * - ``false``
     - ``false``
     - Channel is clear and unreserved; the node may proceed once initial listen finishes.
   * - ``true``
     - ``true``
     - Measured in-band power exceeded the threshold (signal, collision, or elevated noise—even if nothing decoded).
   * - ``false``
     - ``true``
     - Water is quiet, but the window overlaps a **logical reservation** from an earlier decoded repeat announcement.

By default, :ned:`JanusMac` compares its 100 ms power average against a fixed
background estimate; make sure that estimate matches the integrated in-band
background power of your scenario. Alternatively, setting
``backgroundEstimationMode = "adaptive"`` enables automatic noise-floor
tracking: the MAC computes its initial baseline from 22 consecutive 100 ms
windows while access is pending, and updates subsequent eligible windows faster
during idle periods than during busy ones. Inspect the ``backgroundEstimate``
vector in the ``AdaptiveBackground`` example (which runs over stable synthetic
noise) to watch convergence.

Single-repeat reservations and emergency preemption
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Enabling ``singleRepeatService`` on an original-band sender with fixed
background sensing grants one scheduled follow-up opportunity exactly **9 s**
after its baseline announcement starts. The reservation expires automatically
if access is busy at that instant or if the matching follow-up frame is absent.
If an **emergency** packet sits at the head of the FIFO queue while the radio
is free, it can cancel the pending repeat and bypass ordinary access; an
emergency queued *behind* another packet still waits its turn in FIFO order.

In ``examples/janus``, run ``SingleRepeat`` with seed 0.
``announceSingleRepeat`` queues the announcement and its follow-up.
The departures occur at 2.2 s and 11.2 s. Measure the 9 s gap from
the **start** of the announcement. Compare the radio events with
``channelPower``, ``energyBusy`` and ``accessBusy`` to explain a deferral.

Choose a reception model
------------------------

To sample packet losses, pair :ned:`JanusPerNode` with
:ned:`AcousticPerMedium`. Supply a baseline profile and a packet error
rate (PER) table. The receiver uses both the 0.2 s preamble and the
0.9 s encoded data phase to make one decision for the whole frame.

See :doc:`ch-acoustic` for guidance on choosing between threshold and PER-table
receivers, explore the :doc:`JANUS showcases </showcases/janus/index>` for
worked experiments on sound speed, contention, mobility, and repeat scheduling,
and continue with :doc:`ch-observations` to turn validated JANUS receipts into
timestamped marine observations over UDP.

.. tip:: How much of a short alert is useful data?

   Divide the 64 logical bits by 1.100 s. Even counting the checksum
   and control fields gives only about 58 logical bits per second of
   channel occupancy for this frame. Application throughput is lower
   still when you count just the application bits and include the wait
   for access. For bulk data, consider the other underwater
   :doc:`links <ch-acoustic>` after the initial exchange.
