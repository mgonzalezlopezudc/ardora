How long can shore predict a silent ship's position?
====================================================

A ship stops transmitting for 90 s. Why does the coast station
spend **140 consecutive seconds** without a predicted position?

The tracker can extrapolate a recent fix while the ship is silent.
When the transmitter restarts it still needs a reporting opportunity.
Follow the last usable prediction and the first new report in
ARDORA. The gap between those events is the outage on the chart.

At 150 s the ship shuts down. At 240 s it restarts. On shore the
tracker has its own clock. Each time it decodes a position report,
it keeps the fix and starts counting how long it has been since
that update. Follow the three rows from left to right.

A **fix** is a measured position. At :ned:`AisShoreStation`,
:ned:`AisReporting` passes decoded reports to :ned:`AisVesselTracker`. The
tracker can keep the last fix on display after it has stopped projecting the
ship’s motion. Read the two rows of the timeline separately. A stationary
marker may simply be an old fix.

.. figure:: figures/outage.svg
   :width: 100%
   :alt: The ship is offline from 150 to 240 seconds. The prediction disappears at the 161 second sample and the fix at 166. Both return at 301 seconds.

   Each coloured interval in the bottom two rows covers the samples
   at which the tracker can supply that output. Between 161 and 166 s
   the display can still mark the last fix, but the tracker has stopped
   moving it forward.

After restarting, the ship listens to learn which slots its neighbours
use. It must still transmit a new report and the shore receiver must
decode it. The next update arrives at about 300.158 s. The first
one-second sample that can show it is at **301 s**.

.. video:: vesseltracking-packets.mp4
   :width: 100%
   :align: center

Watch the interval after the ship returns at 240 s. This earlier
recording of ``TrackingOutage`` shows slightly different transmission
slots. Use the reception times in your own run for the age calculation.

When does prediction help?
--------------------------

A static last-position display freezes a ship at its last decoded fix
:math:`\mathbf{p}_0` received at time :math:`t_0`. Constant-velocity dead
reckoning advances that fix forward along the reported velocity
:math:`\mathbf{v}_0` for the report's age :math:`\Delta t = t - t_0`:

.. math::

   \hat{\mathbf{p}}(t) = \mathbf{p}_0 + \mathbf{v}_0 (t - t_0).

At v = 5 m/s, a ship covers 100 m in 20 s. On a straight leg at constant
speed, dead reckoning removes nearly all of that lag.

Now suppose the vessel executes a 90° turn immediately after transmitting its
report while maintaining the same speed. After Δt = 20 s,
the extrapolated point lies vΔt = 100 m along the old
heading while the real vessel lies 100 m along the new one,
yielding a Euclidean error of

.. math::

   e_{\text{DR}} = \sqrt{(v\Delta t)^2 + (v\Delta t)^2} = \sqrt{2}\,v\Delta t \approx 141\;\text{m}.

Simply holding the last reported position would have missed by only
100 m. Extrapolation therefore degrades as a report ages
whenever maneuvers are possible.

The turn is deliberately abrupt. On a real track, velocity errors,
gradual turns and currents can all shift the prediction. A short
prediction horizon can remove large errors from your average simply
by leaving the screen blank more often. Count those blank intervals.

When does the shore display change?
-----------------------------------

Read four times separately. The navigation trace says where the ship
was at a given instant. The ship reports a fix. The shore station
receives it later. Finally, an observer samples the tracker once a
second. The observer may first notice a change almost a second after
it happened.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 24-33

For a concrete example, find the ``TRACK`` row at 141 s in
``TrackingOutage-0.csv``. The fourth field gives the sample time and
the sixth gives the age. Here each tick represents a picosecond.
The age is 735,722,198,812 ticks, about 0.736 s. Subtract it from
141 s. **The last update was at 140.264 s.** By shutdown it was
already 9.736 s old.

.. list-table:: What the observer sees as the report ages
   :header-rows: 1

   * - Rule in this scenario
     - Age reaches limit
     - First sample showing the change
   * - Mark the track stale after 15 s
     - 155.264 s
     - 156 s. The prediction is still present.
   * - Stop extrapolating after 20 s
     - 160.264 s
     - 161 s. Only the last fix remains.
   * - Expire the fix after 25 s
     - 165.264 s
     - 166 s. Both positions are blank.

Count the missing predictions from 161 through 300 s inclusive.
The tracker bridges the first 11 s of the outage. Waiting for the
first new sample adds 61 s after restart. That gives the original
90 − 11 + 61 = **140 s**. These limits belong to this scenario.
They are independent of the ship's reporting interval.

How to compare the tracks
-------------------------

Use ``ReliableTracking`` as the baseline. ``TrackingOutage`` takes
the same ship offline partway through its straight route.
``ManeuveringVessel`` changes the route. Match each CSV to the right
navigation trace or even a perfect fix can appear far from the ship.

Run from ``showcases/ais/vesseltracking``. After the 60 s warm-up,
``analyze-tracking.py`` compares each available position with the
reference position at the **sample time**. It counts every sample,
including the blank ones, when it computes availability.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in ReliableTracking TrackingOutage ManeuveringVessel; do
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
       track=linear.csv
       if [ "$c" = ManeuveringVessel ]; then track=maneuver.csv; fi
       python3 analyze-tracking.py "$runs/$c-0.csv" "$track"
   done

.. list-table:: Run 0, seed set 0, 300 samples per case
   :header-rows: 1

   * - Case
     - Positions
     - Predictions
     - Mean prediction error
   * - ``ReliableTracking``
     - 299
     - 299
     - 0.193 m
   * - ``TrackingOutage``
     - 164
     - 159
     - 0.195 m
   * - ``ManeuveringVessel``
     - 299
     - 299
     - 0.222 m

Both straight routes give a mean prediction error near 20 cm.
Yet the outage removes 140 of the 299 predictions. One sample at
60 s lacks a prediction in both runs. That leaves **159 out of 300**
samples with predictions during the outage experiment, or 53%.

To see how a similar gap can arise while the transmitter stays
online, compare :doc:`consecutive losses <../../trafficdensity/doc/index>`
with the :doc:`radio horizon </doc/src/users-guide/horizon>`.

Explore radio coverage
----------------------

Additional configurations in ``omnetpp.ini`` isolate link-budget and earth
geometry effects:

* **Flat vs. spherical geometry** compares flat local coordinates at 1, 5, 20,
  and 40 km against WGS84 ECEF coordinates at the same mean-radius distances.
* ``AntennaHeightCoverage`` varies shore antenna height across 10, 30, and
  50 m on a 20 km link while keeping the navigation reference at sea level.
* ``GmskCoverage`` exercises the calibrated packet-level GMSK receiver on
  a 5 km lossy flat-sea link.
* ``FleetCoverageFreeSpace`` and ``FleetCoverageMaritime`` share
  ``fleet-tracks.ini`` along with identical seed, transmit power, station
  profiles, and receiver settings. Navigation and antenna providers share
  timestamped horizontal waypoints at their respective altitudes
  (``Generate-fleet-tracks.py`` reproduces the input and can export
  ground-truth navigation CSV files). The maritime variant uses horizontal
  polarization so that short initial intra-cluster links stay within the
  supported P.526 admittance domain.

Check the units before comparing the CSV files. Times are simulation ticks,
frequency is in hertz and desired signal power is in watts. Delivered
coordinates and motion use AIS integer codes. Tracker coordinates are in
degrees. Missing values are blank. A complete run ends with ``COMPLETE``.

Download the simulation configuration:
:download:`omnetpp.ini <../omnetpp.ini>`
