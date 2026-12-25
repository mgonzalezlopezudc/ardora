How long does each ship disappear in a busy harbour?
====================================================

Suppose a coast station decodes 110 of 120 position reports. Does it
have a good picture of the harbour? Ten missed reports spread
over ten vessels leave a different chart from ten consecutive
misses for one vessel.

Measure the longest gap for each ship alongside the fleet total.
The first comparison increases the population in one harbour.
The last spreads the ships across four clusters. A slot one ship
can reuse may still be busy at a receiver that hears two clusters.

In ``LowLoad`` and ``HighLoad`` one self-organizing Class B vessel
shares the channel with Class A vessels. In ``HighLoad``, run 0 uses
500 Class A vessels and run 1 uses 750. Use ``MixedFleet`` for both
Class B access profiles. ``RegionalScalability`` records radio
transmission counts across four clusters with the detailed observer
disabled. Those counts alone cannot recover each vessel's update
gaps at shore.

Run the commands in ``showcases/ais/trafficdensity``. Allow one
second after the measurement window for pending outcomes. Keep this
interval the same across runs.

.. video:: trafficdensity-packets.mp4
   :width: 100%
   :align: center

``LowLoadFingerprint``, run 0. Three ships transmit at the same instant on
161.975 MHz. Compare the arrival offsets at the shore receiver in this
excerpt from the fleet recorder.

In :ned:`AisTrafficDensity` each ship’s :ned:`AisMac` chooses slots from the
announcements it has heard. When two ships choose the same slot, their bursts
can overlap at :ned:`AisShoreStation`. For runs with
:ned:`AisMeasurementObserver` enabled, group the decoded positions by vessel
identity and sort them by reception time. Find the longest wait for a new
position **on each track** before comparing fleet averages.

What makes a channel busy?
--------------------------

Measure time at a single receiver on a single frequency. Suppose two 20 ms
bursts arrive within a 100 ms window and overlap by 5 ms. Together the
transmitters offer 20 + 20 = 40 ms of airtime, yet the
receiver sees at least one active burst for only

.. math::

   20 + 20 - 5 = 35\;\text{ms} \quad (35\%\;\text{occupancy}),

including 5 ms with both signals present. A receiver may still
decode the stronger one. Calling those 5 ms a packet loss would
confuse an overlap with its possible consequence.

The simulator can register a weak arrival even when the real question
is whether the radio could sense it. **Unthresholded occupancy**
includes all modelled arrivals. Apply a power threshold to count only
the time covered by arrivals that meet it. To find out which reports
got through, inspect the decoder as well.

Who went missing?
------------------

Return to the 120 reports. Suppose ten ships each send twelve times,
ten seconds apart. Each ship's first and last reports arrive. Lose ten
reports in each of two ways.

.. figure:: figures/lost-updates.svg
   :width: 700px
   :alt: Two grids of 10 ships by 12 reports. Ten losses on one ship give a 110 second gap. One loss per ship gives a longest gap of 20 seconds.

   Read along a row to follow a ship. A cross is a missed update.
   Count the spaces between the last good fix before a gap and
   the next good fix. Both panels have the same delivery fraction.

* **One ship loses ten in a row.** The station gets its first report
  at 0 s and its next at 110 s. There are eleven ten-second intervals
  between them.
* **Each ship loses one.** Each gap spans two intervals, or 20 s.
  With a 30 s age limit and negligible delivery time, every ship
  stays current throughout the watch.

The first pattern leaves one vessel over the age limit for 80 s.
The second leaves none. The grids illustrate an accounting problem.
Real ships need not share a cadence or send at the same instant.
See :doc:`the age calculation </doc/src/users-guide/freshness>` to
apply the same test to a log with irregular arrivals.

From local slot choices to a fleet measurement
----------------------------------------------

Each vessel chooses from the reservations it knows about. The
shore station may know about other transmitters too. Start with
``LowLoad`` to see what the single Class B self-organizing (SO)
station heard. Compare its local map with the receiver's log.

In the compact layout, ships are placed on a 25-column grid spaced 50 m apart
east and south, with the shore receiver at (250, 250) m.
Class A vessels move at 5 m/s and the other profile moves at 8 m/s. The
low-load configuration adds one self-organizing Class B vessel to 100 Class A
vessels; to inspect how it selects slots in Qtenv, expand ``ship[100].mac``
and compare the vectors recorded below:

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 30-39

Start with the evaluated frame and frequency, then compare the candidate slot
count and selected frequency against the two channel-occupancy vectors. Higher
local occupancy narrows the pool of clean candidates, yet even a locally
uncontested slot can still collide with another burst at shore—which is why
confirming overlap requires the shore receiver's own arrival records.

Keep the population comparable
------------------------------

Suppose every original ship keeps its delivery fraction, but all
the new ships are too far away to reach shore. The fleet average
falls even if nothing changes for your original ships. Record the
fleet average and then restrict the calculation to the **same 100
Class A ships**. This second comparison keeps the population fixed.
New neighbours can change both interference and the stations' slot
choices.

In the separated scenario, those 100 Class A vessels keep their exact
positions and trajectories while the 401 added vessels are shifted 30 km away
(compressed visually on the map; always measure range from model coordinates).
At 30 km, the simulator still records weak RF arrivals at shore even when
their interference power is small—so the analysis explicitly separates
physical arrival, time overlap, PHY decoding, and application delivery.

Finally, because thousands of packets within a single run share the same
evolving SOTDMA slot reservations, treating each packet as an independent
sample would severely overstate statistical precision. Instead, pair each
compact run with its matched-seed separated run and take the per-seed
difference before summarizing across seeds.

Load and shore tracking
-----------------------

``CompareLowLoad`` (101 vessels) and ``CompareHighLoad`` (501 vessels) share
the compact layout, sample every vessel at the shore tracker, and run across
the same five seed sets for 240 simulated seconds. The analyzer evaluates the
60–239 s window, reserving the final second for in-flight receptions to finish
(each 501-vessel release run takes several minutes):

.. code-block:: sh

   ardora --release -u Cmdenv -c CompareLowLoad -r 0
   ardora --release -u Cmdenv -c CompareHighLoad -r 0
   python3 analyze-traffic-density.py results/CompareLowLoad-0.csv
   python3 analyze-traffic-density.py results/CompareHighLoad-0.csv

Use runs 1 to 4 for the remaining matched seeds. Before averaging,
decide which of the following questions you want to answer.

* **Delivery.** What fraction of the transmitted position reports
  reached shore?
* **Awareness.** At how many samples did the tracker retain a
  position and mark it fresh under its own age rule?
* **Freshness.** How often did shore have information generated
  within the last 30 s? A newly received report can already be old.

The :download:`recorded results <../comparison-results.csv>` supply
the points for the figures below. Compare your run with the matching
seed. A change to slot selection can change many later transmissions
even with the same seed.

In the five recorded pairs, mean delivery fell from 54.8% with 101
ships to 8.9% with 501. Mean age rose from 11.7 to 33.4 s where age
was defined. This average omits time before shore knows anything
about a ship. Check age coverage too. The fraction of *all* eligible
vessel-time with fresh information fell from 79.5% to 17.5%.

.. figure:: figures/load-and-freshness.png
   :alt: Paired seed results for shore delivery, age, freshness, and tracker awareness

   Follow one colour from 101 to 501 vessels. In the age panel
   a higher value means an older display. In the freshness panel
   a higher value means more usable time. Check both panels before
   comparing the absolute heights of the points.

Fleet separation and shore reception
------------------------------------

``CompareSeparatedHighLoad`` displaces the 401 added vessels by 30 km along
the positive scene Y axis while keeping the shore station, transmit powers,
reception thresholds, fleet size, and the original 100 Class A trajectories
identical to ``CompareHighLoad``:

.. code-block:: sh

   ardora --release -u Cmdenv -c CompareSeparatedHighLoad -r 0
   python3 analyze-traffic-density.py results/CompareHighLoad-0.csv --first-class-a-vessels 100 --overlap
   python3 analyze-traffic-density.py results/CompareSeparatedHighLoad-0.csv --first-class-a-vessels 100 --overlap

Inspect the shore rows for the common 100 vessels. The overlap count uses the stored arrival times of bursts on the same
frequency. Even a weak signal from a distant vessel counts if it arrives
during another burst. Next, check how many *overlapping reports* are
delivered. A receiver close to one sender may still decode its stronger
signal.

In the five recorded pairs, moving the added group 30 km away lifted
mean delivery for the common 100 vessels from 9.3% to 50.4%, and boosted
delivery among their overlapping reports from 1.3% to 46.3%.

.. figure:: figures/fleet-topologies.png
   :alt: Initial vessel and shore positions for the three configurations

   Initial layouts for the three configurations; the separated case extends
   the scene Y axis to display both groups while keeping the shore station and
   the common 100 vessels fixed.

.. figure:: figures/geometry-delivery.png
   :alt: Paired shore delivery results for all reports and overlapping reports

   Paired-seed shore delivery for the common 100 Class A vessels across all
   reports and across overlapping reports.

.. figure:: figures/shore-packet-flow.png
   :alt: Radio transmissions branch into failed PHY receptions and decoded position reports

   Seed-0 packet flow through the shore receiver for both 501-vessel
   configurations; every report in these two runs produced a cached shore
   arrival and a completed PHY record.

View the configurations in Qtenv
--------------------------------

To inspect the same simulations graphically, override the network type to
:ned:`AisTrafficDensityView`. Because the separated layout compresses the scene Y
axis to fit both groups on screen, several vessel rows project onto the same
pixels—use the topology plot above for exact station counts. Press Ctrl+L to
hide module labels and disable next-event markers in Qtenv preferences so the
vessel symbols stay legible:

.. code-block:: sh

   ardora --release -u Qtenv -c CompareLowLoad -r 0 \
     --network=ardora.showcases.ais.trafficdensity.AisTrafficDensityView \
     '--*.sceneVisualizer.viewScale="0.62 0.7"'
   ardora --release -u Qtenv -c CompareHighLoad -r 0 \
     --network=ardora.showcases.ais.trafficdensity.AisTrafficDensityView \
     '--*.sceneVisualizer.viewScale="0.62 0.47"'
   ardora --release -u Qtenv -c CompareSeparatedHighLoad -r 0 \
     --network=ardora.showcases.ais.trafficdensity.AisTrafficDensityView \
     '--*.sceneVisualizer.viewScale="0.62 0.0157"'

.. figure:: figures/qtenv-low-load.webp
   :alt: Qtenv canvas of the compact 101-vessel configuration

   The 101-vessel compact grid and shore station in Qtenv at initialization.

.. figure:: figures/qtenv-compact-high-load.webp
   :alt: Qtenv canvas of the compact 501-vessel configuration

   The 501-vessel compact configuration in Qtenv at initialization.

.. figure:: figures/qtenv-separated-high-load.webp
   :alt: Qtenv canvas of the 501-vessel configuration with two groups

   The separated 501-vessel configuration in Qtenv at initialization, with both
   fleet groups visible along the compressed Y axis.

Run ``python3 plot-comparisons.py doc/figures`` (Matplotlib 3.7 or later) to
regenerate the performance charts and diagrams from ``comparison-results.csv``
and the documented initial geometry. That CSV summarizes seed sets 0 through 4
over the same 60–239 s measurement window used above.

Longer research runs
--------------------

``LowLoadResearch`` and ``HighLoadResearch`` sample the entire configured
fleet at the shore tracker across five seed sets per population. Pass
``--warmup 600 --drain 1`` to analyze the 1,800-second measurement window
(the CSV retains pre-window deliveries so initial ages are well defined). Use
these longer runs for independent replications once you have verified your
warm-up interval and runtime budget.

Download the simulation configuration:
:download:`omnetpp.ini <../omnetpp.ini>`
