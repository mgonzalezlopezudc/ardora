Three maritime networking labs
==============================

.. image:: ../../../doc/src/chapter-art/photorealistic/three-reasons-for-silence.svg
   :alt: A missing delivery can depend on power at the underwater receiver, overlapping bursts or the wait for a new contact.

Three receivers deliver zero packets. In the first network the signal
may be too weak. In the second, two strong packets may have overlapped.
In the third, a perfectly good packet may be waiting in storage.

Choose a measurement that would distinguish those explanations before
changing anything. Received power helps with the first. For the second,
plot both arrivals on the receiver's clock. For the third, mark the
next time the satellite can accept a transfer and the next time it can
forward one. Each lab gives you a pair of runs to test your reasoning.

Each lab takes about an hour. Before you change a setting, choose the
observation that would tell you why the receiver was silent.

Use the :doc:`physics explorer <explorer>` to calculate one expected
result. Then run the corresponding pair of ARDORA configurations
in ``Cmdenv``. Check the prediction against the recorded events
before reading the answer.

What to record for each comparison
----------------------------------

Keep a prediction, a measurement and an explanation for each pair.
If the receiver delivers nothing, record zero deliveries and leave
delivery delay undefined. A delay of zero would mean instant delivery.

Follow :doc:`/install` for a release build. Start each lab in a fresh
Bash shell at the ARDORA root with OMNeT++, INET and ARDORA loaded.
Each lab prints the path to a new results directory.
Keep it for the comparison. Counts must match exactly. Round delays to
four decimal places in seconds and energy to two decimal places in joules.

.. contents:: Labs on this page
   :local:
   :depth: 1

---

Lab 1. Can sound and light reach the same receiver?
---------------------------------------------------

**Would you put a second modem on the sensor?** A short optical
burst could save energy. But the operator needs readings at shore.
Keep two accounts as you work, the energy spent by the sensor and
the number of distinct readings received. A cheap transmission can
be an expensive way to deliver data.

Sound spreads and is absorbed as it travels through water. Light also loses
power to absorption and scattering, and the receiving aperture must lie in
the beam. A receiver threshold turns a continuous change in received power
into a discrete success or failure in these examples.

**Preparation (10 min)**

Open the :ref:`acoustic <maritime-explorer-acoustic>` and
:ref:`optical <maritime-explorer-optical>` link budgets in the explorer:

1. Compute the acoustic propagation delay and transmission loss at
   d = 25 m vs. d = 3000 m (12 kHz,
   k = 1.5).
2. Keep the beam aligned over 10 m. Compare two illustrative
   extinction coefficients, 0.10 and 0.60 m⁻¹. The second leaves
   :math:`e^{-(0.60-0.10)10}` times the received power of the first.
   Check the ratio in the explorer before inspecting the threshold.

The explorer uses 12 kHz in this exercise. Step 1 uses the
:ned:`AcousticInterface` default of 11.52 kHz and fixed background
noise. Compare the travel times directly. To compare power or noise
you would also have to match the carrier, transmit power, bandwidth
and noise model. The far run changes horizontal distance to 3,000 m
and keeps the 15 m difference in height.

**Experiments (35 min)**

Compare each change with its saved baseline.

.. code-block:: bash

   cd tutorials/maritime
   results=$(mktemp -d)
   echo "$results"
   ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/near"
   ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/far" \
       '--*.buoy.mobility.initialX=3000m'
   ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/cutoff" \
       '--*.buoy.mobility.initialX=3000m' \
       '--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-80dBm'
   awk '/buoy.app\[0\] packetReceived:count / {print FILENAME, $NF, "received"}
        /buoy.app\[0\] endToEndDelay:histogram/ {delay=1}
        delay && /^field mean / {print FILENAME, $3, "s"; delay=0}' "$results"/*/Step1-*.sca

   ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/hybrid"
   ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/acoustic" \
       '--*.sensor.app[0].opticalAvailability="40s 41s"'
   for rate in 0.32 0.34; do
       ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/ext-$rate" \
           "--*.opticalMedium.pathLoss.extinctionCoefficient=${rate}per_m"
   done
   grep -E 'sensor.energyStorage powerConsumption:timeavg |shore.app\[0\] unique ' \
       "$results"/*/Step3-*.sca

**Explain your results (15 min)**

- **Check 1 (30%)** Report mean ``endToEndDelay`` at 25 m (``0.2055 s``) vs.
  3000 m (``2.1888 s``) and explain why ``-80 dBm`` drops all 3 frames.
- **Check 2 (40%)** Multiply each mean sensor power by 18 s. Explain
  why the hybrid run uses **4.45 J** and the acoustic control **7.95 J**.
  How would the percentage saving change if both sensors continued
  listening for another minute with no more traffic?
- **Check 3 (30%)** Increase ``opticalMedium.pathLoss.extinctionCoefficient``
  from 0.32 to 0.34 per metre. Explain why three deliveries become one.
  Check the 10 µW detection threshold at 10 m. Then divide sensor
  energy by unique receipts at shore. Both sensors spend about
  4.45 J in 18 s, so the cost rises from **1.48 to 4.45 J per
  delivered reading**. Why can a transmitter spend the same energy
  even if the receiver misses two bursts?

The last ratio charges the sensor's entire run, including listening,
to its successful readings. It excludes energy at the buoy and shore.
With zero deliveries the ratio is undefined.

---

Lab 2. Sharing the channel with a moving vehicle
------------------------------------------------

Underwater sound travels roughly 1,500 m in a second. Two nodes can
therefore begin transmitting before either hears the other, even though
both signals later overlap at the receiver. A moving vehicle adds another
complication. Measurements taken seconds apart may describe different
positions.

**What can a node learn by listening?** In the first experiment
three sensors have data ready at the same instant. Ask which of
them can tell that a neighbour is about to send. In the second,
a moving relay needs a position estimate before it can forward.
Ask whether the ranges it has collected describe the same position.

**Preparation (10 min)**

Open :ref:`maritime-explorer-dbr` and :ref:`maritime-explorer-mac` in the explorer:

1. At the defaults, calculate the chance of an overlap for independent
   ALOHA starts. Would that probability apply if all three sources
   emitted on the same clock tick? In the :doc:`arrival diagram
   </doc/src/users-guide/sharing>` set B's start to zero. Move the
   buoy and watch which signal arrives first. Use the :ref:`pilot diagram
   <ug:tone-round>` to distinguish stations from active senders.
2. At 1.5 m/s over three seconds the vehicle travels 4.5 m. How far
   is each endpoint from the midpoint? Explain why that distance
   alone cannot tell you the error in a range to a particular anchor.
   Sketch a beacon ahead of the vehicle and one off to the side.
   Check your sketch against the :ref:`range diagram <ug:underwater:guidance>`.

**Experiments (35 min)**

**Part IV. Can listening prevent a collision?** From the repository
root, run the three access rules against the same nine offers.
For each one, count the distinct observations at the buoy.

.. code-block:: bash

   cd showcases/maritimecapstone
   results=$(mktemp -d)
   echo "$results"
   for cfg in ContentionUnscheduled ContentionFama ContentionTLohi; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   grep 'buoy.app\[0\] sinkUnique ' "$results"/Contention*.sca

**Part V. Can the relay use its ranges?** After :doc:`sensor fusion
</doc/src/users-guide/fusion>`, continue in the same shell. If you
start here, first enter ``showcases/maritimecapstone`` and create
``results`` as above. Look for an unavailable estimate before
blaming interference for an empty sink.

.. code-block:: bash

   for cfg in MobileLocalizedVbf MobileUncompensatedVbf; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   grep -E 'relay.app\[0\] estimateUnavailable |buoy.app\[0\] sinkUnique ' "$results"/Mobile*.sca

**Optional 3D comparison.** Keep all five runs together for the
combined plots. Install NumPy and Matplotlib and enable INET's
``VisualizationOsg`` before building both libraries as described in
:doc:`/COMPATIBILITY`. Only the sixth run needs this feature.

.. code-block:: bash

   ardora --release -u Cmdenv -c MobileLocalized3d -r 0 --result-dir="$results"
   python3 analyze_capstone.py "$results" --plot-dir "$results/plots"
   grep -E 'relay.app\[0\] estimateUnavailable |buoy.app\[0\] sinkUnique ' "$results"/Mobile*.sca

To inspect the 3D scene interactively, optionally run the following command.

.. code-block:: bash

   ardora --release -u Qtenv -c MobileLocalized3d -r 0 --result-dir="$results/view"

**Explain your results (15 min)**

- **Check 1 (40%)** Explain why ``ContentionUnscheduled`` (``0 / 9``) and
  ``ContentionFama`` (``0 / 9``) collapse while ``ContentionTLohi`` achieves
  ``9 / 9``. Read the first backoff draws in the
  :doc:`capstone </showcases/maritimecapstone/doc/index>`. Explain
  why two instruments could still choose the same next slot.
- **Check 2 (40%)** Contrast ``MobileLocalizedVbf`` (``estimateUnavailable = 0``,
  ``sinkUnique = 3``) against ``MobileUncompensatedVbf`` (``estimateUnavailable = 3``,
  ``sinkUnique = 0``). Both use live positions. Check the
  :ref:`motion controls <capstone-motion-controls>` before deciding
  whether fusion was necessary.
- **Check 3 (20%)** Draw a timeline for one missing delivery in each
  experiment. Mark the first event that distinguishes the two causes.
  For the optional extension, attach ``contention_comparison.svg`` and
  ``multihop_comparison.svg``. Check that the relay's unavailable
  estimate count and the buoy's unique delivery count match for
  ``MobileLocalized3d`` and ``MobileLocalizedVbf`` in Cmdenv.

---

.. _lab-3-dtn-custody-multi-satellite-leo-handover-60-min:

Lab 3. Can the buoy wait for the next satellite?
------------------------------------------------

A low Earth orbit satellite moves across the local sky. Its pass is the
interval during which it is visible under the chosen elevation constraint.
Visibility is only an opportunity. The schedule, the available capacity and
later connections determine whether the observation reaches its destination
while still useful.

**Is another satellite enough to save the reading?** Mark the pass when a
satellite comes into view. Then find the first time the ground relay can
forward the reading. Compare the actual arrival at shore with the reading’s
deadline. An earlier pass can leave the reading waiting for exactly the same
ground connection.

**Preparation (10 min)**

Open :ref:`maritime-explorer-vdesat` in the explorer:

1. For a 600 km LEO orbit at 10° minimum elevation, compare the overhead pass
   duration and in-plane revisit gap for N = 2 vs. N = 4
   satellites.
2. Suppose a ship takes a reading just as a pass ends and the user
   accepts readings up to 30 minutes old. Subtract each gap from
   that allowance. What still has to happen in the time left?
   This is a planning exercise. The simulation below uses separate,
   much shorter time limits to make expiry easy to observe.

**Experiments (35 min)**

The orbit calculator assumes overhead passes. The
generator below samples trajectories and selects visibility windows.

.. code-block:: bash

   cd tutorials/maritime
   results=$(mktemp -d)
   echo "$results"
   ardora --release -u Cmdenv -c Step4 -r 0 --result-dir="$results/default"
   ardora --release -u Cmdenv -c Step4 -r 0 --result-dir="$results/expiry" \
       '--*.shore.app[1].maxRecordAge=8s'
   grep -E 'dtnAdmitted |shore.app\[1\] (unique|expiredAtDestination) ' "$results"/*/Step4-*.sca

   cd ../../showcases/vdes/constellation
   for cfg in ConstellationHandover ConstellationTwoPassDelivery ConstellationTwoPassMissedContact; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   grep -F 'satelliteHandovers:last' "$results/ConstellationHandover-#0.sca"
   awk '$1=="vector" && $3 ~ /ship\[0\]\.satMac$/ && $4=="activeSatelliteId:vector" {id=$2}
        id && $1==id {print $3, "s, active satellite", $4}' "$results/ConstellationHandover-#0.vec"
   grep -E 'groundRelay.agent (udpSubmitted|expired|storedRecords) |shore.app\[1\] unique ' \
       "$results"/ConstellationTwoPass*.sca

   config="$results/passes.ini"
   printf 'include %s/omnetpp.ini\n\n[Config GeneratedPasses]\nextends = ConstellationObservation\n' "$PWD" > "$config"
   python3 generate_leo_pass.py \
       --altitude-km 600 --inclination-deg 97.8 --num-sats 4 \
       --min-elevation-deg 10 --duration-s 3600 --sample-step-s 30 >> "$config"
   grep -E '^# Satellite|groundRelay.app\[0\].contacts' "$config"
   ardora --release -u Cmdenv -f "$config" -c GeneratedPasses -r 0 --result-dir="$results"
   grep -F 'shore.app[1] unique ' "$results/GeneratedPasses-#0.sca"

**Explain your results (15 min)**

- **Check 1 (30%)** Explain why ``maxRecordAge = 8s`` in ``Step4`` delivers
  ``unique = 2`` and ``expiredAtDestination = 1`` while admitting all 3 bundles
  at the buoy.
- **Check 2 (35%)** Confirm ``satelliteHandovers:last = 2`` on both vessels in
  ``ConstellationHandover`` and describe the Pass 1 → Pass 2 bulletin expiry
  transition for ship 0 (1 → 0 → 2 → 0, where 0 means no active satellite assignment).
  Explain why the two delivery runs both acquire the second
  satellite but only one delivers the second record to shore. Expect two
  unique records for the delivery run and one for the missed contact.
  Both relays report one expiry. Which copy expired? Check your
  explanation against the :doc:`relay timeline </showcases/vdes/constellation/doc/index>`.
- **Check 3 (35%)** Inspect the generated 4-satellite Keplerian pass windows
  and explain how ``BundleUdpCla.pacingSeconds`` limits submissions per ground
  contact. Count the opening instant and exclude the closing instant.
  The generated example delivers one unique record. Visibility alone does
  not determine how many observations are ready to send.

Following up a result
---------------------

- :doc:`Maritime Seabed-to-Shore Tutorial <index>`
- :doc:`Learning paths, model choices and glossary <learning-map>`
- :doc:`Interactive Maritime Physics Explorer <explorer>`
- :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`
- :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`

Check your reasoning against :doc:`Appendix J </doc/src/appendices/j>`
after recording your own predictions and results.
