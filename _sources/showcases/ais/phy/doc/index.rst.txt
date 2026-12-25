When does interference disrupt an AIS report?
=============================================

Two overlapping AIS transmissions give a monitor the same minimum
signal-to-noise-and-interference ratio in two runs. Can they still
produce different packet error probabilities?

A receiver uses the training sequence near the start of the burst
to acquire timing. Interference there and interference confined to
the tail disturb different parts of its work. Vary the second
transmitter's timing in ARDORA and compare the threshold and
Gaussian minimum shift keying (GMSK) receivers.

Compare the blue training interval and the orange overlap in the
:ref:`burst diagram <ais-phy-overlap>`. The worst signal quality is
the same in both runs. What changes is when the interference begins
and how much of the report it covers.

In :ned:`AisPhyShowcase`, two stations transmit towards :ned:`AisPhyMonitor`.
Its :ned:`AisReceiver` evaluates the signal where the bursts arrive. Read the
packet error probability there, then check whether :ned:`AisReporting`
received a decoded report. A probability describes the chance of failure. A
single decoded report gives one outcome.

.. figure:: figures/paths-to-monitor.svg
   :width: 700px
   :alt: In TrainingOverlap the wanted burst travels 1,000 m, arriving at 5.003336 ms. The second travels 1,259 m and arrives at 5.420866 ms.

   Put your finger on the monitor. Which transmitter started first?
   Which wave travelled farther? Both differences contribute to
   the time between arrivals.

.. video:: phy-packets.mp4
   :width: 100%
   :align: center

``TrainingOverlap``, run 0. The interfering burst follows the source by
about 417 µs. The recording extends the run from 60 ms to 20.06 s to show
repeated overlaps.

From a burst to a decoding decision
-----------------------------------

Start with the powers in ``TrainingOverlap``. The wanted burst
arrives at about −101 dBm and its competitor at −103 dBm.
That 2 dB lead means about 1.58 times the power.
Convert each level to milliwatts using
:math:`P_{\rm mW}=10^{P_{\rm dBm}/10}` before adding powers.
During the overlap the ratio of signal to noise and interference is

.. math::

   \text{SNIR} = \frac{P_s}{N + P_i}.

The numerator is the wanted power. The denominator includes both
the background noise :math:`N` and the competing burst :math:`P_i`.
The noise cuts the lead to about 1.83 dB. Outside the overlap the
competing term vanishes. The receiver can therefore see very different
conditions during a single report.

A receiver needs to find the start of the report before reading it.
In this experiment an 8-bit power ramp precedes 24 alternating training
bits. Their known pattern helps the receiver align its timing. An
interferer that starts during the ramp can disturb this process even
before the first information bit arrives.

The threshold model checks a minimum ratio. The Gaussian minimum shift
keying (GMSK) model uses the history of the overlap to compute a packet
error probability (PER). A PER of 0.16 means about 16 failures per
100 independent attempts under identical conditions. It tells you
neither which attempts will fail nor the fraction of bits in error.
A single successful reception is quite compatible with that prediction.

Controlling what reaches the monitor
------------------------------------

Keep the two stations fixed. In ``WeakLink`` only the wanted
station transmits and the path has extra loss. In the two overlap
runs we remove that extra loss and switch on the second station.
Compare the two overlap runs with each other to isolate timing.
The weak link answers a separate question about sensitivity.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 27-43

Changing ``utcEpoch`` moves a station's slots along the simulation
clock. Use ``TrainingOverlap`` to check the arithmetic.

#. The wanted burst starts at 5.000 ms. The other starts at
   5.416667 ms. Their separation at departure is 416.667 µs.
#. At 299,792,458 m/s the 1,000 m path adds about 3.336 µs.
   The 1,258.93 m path adds about 4.199 µs.
#. The later burst also travels farther. Add the **difference**
   in travel times to the departure gap. The bursts reach the
   monitor about **417.53 µs** apart.

In ``LateOverlap`` the second transmitter waits until 25 ms.
Its path still adds the same extra 0.864 µs relative to the first.
Keep these small offsets when working from the event log. Round
only when displaying the result.

Read a burst from left to right
-------------------------------

Picture each arriving burst as a time interval from its first arriving energy
to its last:

.. math::

   \Delta t_{\text{overlap}} = \max\bigl(0,\; \min(t_{\text{end},1}, t_{\text{end},2}) - \max(t_{\text{start},1}, t_{\text{start},2})\bigr).

Comparing that overlap span against the ramp-up and training region in the
figure below reveals what a scalar minimum-SNIR metric conceals.

When running comparisons, keep the configuration name fixed while toggling run
0 (threshold receiver) and run 1 (GMSK receiver). To isolate overlap timing,
compare ``TrainingOverlap`` against ``LateOverlap`` at the *same* run number.
Finally, ``SeparateChannels`` serves as a frequency-domain control, confirming
that the dual-channel monitor decodes simultaneous bursts cleanly when they
occupy AIS 1 and AIS 2 independently.

Run the showcase
----------------

Load the OMNeT++, INET and ARDORA environments and launch Qtenv from ``showcases/ais/phy``. Run 0
selects the threshold receiver and run 1 selects the calibrated GMSK receiver:

.. code-block:: sh

   ardora --release -u Qtenv -c LateOverlap -r 0
   ardora --release -u Qtenv -c LateOverlap -r 1

Press **Run** (F5) to watch AIS bursts propagate across the canvas; the
monitor's annotation displays the active reception mode and updates its
decoded-report counter as bursts arrive. For headless batch comparisons across
all four configurations and both receiver models, run:

.. code-block:: sh

   for config in WeakLink TrainingOverlap LateOverlap SeparateChannels; do
       ardora --release -u Cmdenv -c "$config" -r 0..1 || exit 1
   done

Generate the summary chart from the transmitted-report scalars at the sending
MACs and the decoded-report count at ``monitor.reporting`` (using the Python
environment with OMNeT++ result analysis and Matplotlib):

.. code-block:: sh

   python plot.py results results/reception.png

Weak link
---------

``WeakLink`` runs a single transmitter whose added free-space system loss
brings received power down to roughly −114 dBm—well below the threshold
receiver's −107 dBm eligibility cutoff. The threshold receiver therefore
discards every burst (0 decoded). By contrast, the GMSK receiver attempts each
burst with a predicted packet error probability of about 16% for the first
base-station report, decoding 41 of 48 reports over the 300-second run.

Same-channel overlap
--------------------

``TrainingOverlap`` and ``LateOverlap`` use the exact same pair of stations on
AIS 1 (161.975 MHz), arriving at the monitor at about −101 dBm (wanted) and
−103 dBm (interferer). Only the interferer's shore clock shifts between the
two configurations. For the wanted burst at 9,600 bit/s, the 8-bit ramp-up
lasts about 0.83 ms and the 24-bit training sequence occupies the next 2.50 ms.

.. _ais-phy-overlap:

.. figure:: figures/overlap.svg
   :width: 100%
   :alt: Early interference covers training and overlaps 23.85 ms of the burst. Late interference covers just the last 4.27 ms.

   Time is measured from the wanted burst's arrival at the monitor. Blue marks
   the training sequence and orange marks the interfering overlap; the PER
   column gives the GMSK model's error probability for the wanted report. Both
   runs share the same minimum SNIR—only the top run exposes the training
   sequence to interference.

.. list-table::
   :header-rows: 1

   * - Configuration
     - Interferer starts after wanted RF arrival
     - RF overlap
     - Wanted GMSK packet-error probability
     - Wanted report in GMSK
   * - ``TrainingOverlap``
     - 0.418 ms, during ramp-up
     - 23.85 ms
     - 45.6%
     - Lost
   * - ``LateOverlap``
     - 20.001 ms, after training
     - 4.27 ms
     - 11.7%
     - Decoded

The minimum SNIR is about 1.83 dB in both runs. It is low enough
to make the threshold receiver reject both wanted bursts. In the GMSK
model the predicted error probability falls by 33.9 percentage points.
The early overlap covers training **and** lasts 19.58 ms longer.
To measure the cost of disrupting training alone you would have to
hold the overlap duration fixed while changing its position.

Try recovering the first row yourself. A 24.27 ms burst with interference
starting 0.418 ms after arrival has about 23.85 ms exposed. The
26.67 ms slot is longer than the burst. Counting the whole slot as
radio energy would overstate the overlap.

Separate channels
-----------------

In ``SeparateChannels``, the wanted source transmits on AIS 2 (162.025 MHz)
while the second station transmits on AIS 1. Near 10 s the two bursts overlap
for about 19.28 ms. Each monitor receiver listens on a different frequency.
Both the threshold and GMSK models decode both reports during the 9.99–10.06 s
observation window. The warm-up period excludes earlier transmissions.

Inspecting AIS VHF bursts in Qtenv
----------------------------------

Run ``WeakLink`` in Qtenv past ``30 s`` to watch the repeated AIS
bursts in 26.67 ms slots arriving at ``monitor`` in Qtenv's bottom packet log:

.. figure:: figures/qtenv-aisphy-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of WeakLink showing repeated AIS VHF burst frames from source to monitor at 10.005, 16.832, 20.005, and 30.005 s.

   Pick a transmission and find its matching reception at the
   monitor. A row in the radio log shows that energy arrived.
   Check ``monitor.reporting`` separately. In run 0 the log is
   busy even though the application gets no reports.

Results for seed set 1
----------------------

.. list-table::
   :header-rows: 1

   * - Configuration
     - Reports sent
     - Decoded with threshold
     - Decoded with GMSK
   * - ``WeakLink``
     - 48
     - 0
     - 41
   * - ``TrainingOverlap``
     - 2
     - 0
     - 0
   * - ``LateOverlap``
     - 2
     - 0
     - 1
   * - ``SeparateChannels``
     - 2
     - 2
     - 2

Because those counts reflect a single seed set, you can inspect the exact
underlying PER calculation for every attempted GMSK burst by enabling debug
logging on the monitor's receivers. Each decision line prints the transmission
ID, carrier frequency, wanted power, training start time, packet-error
probability, and final outcome:

.. code-block:: sh

   ardora --debug -u Cmdenv -c LateOverlap -r 1 \
       --cmdenv-express-mode=false --cmdenv-log-level=warn \
       '--*.monitor.radio.receiver[*].receiver.cmdenv-log-level=debug'

Here the radio medium treats AIS 1 and AIS 2 as independent channels. On each
channel the GMSK receiver uses the powers of the bursts and the times at which
they overlap to make a packet decision.
