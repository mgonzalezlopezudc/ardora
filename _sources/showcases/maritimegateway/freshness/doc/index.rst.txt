How long does a delivered reading stay useful?
==============================================

Three measurements reach shore. Two arrive within ten seconds
of sampling. For how many seconds does the operator have a reading
at most ten seconds old?

An early delivery can keep the display useful until the next
measurement arrives. A late one may contribute to the archive
without adding any useful display time. Follow the first drop in
the age plot, then compare the cable and terrestrial radio paths
with the same sampling schedule. The :doc:`worked example
</doc/src/users-guide/freshness>` shows how to count the seconds
of fresh display time by hand.

.. figure:: age.svg
   :width: 100%
   :alt: The wired display has a reading after 8 s and VDE-TER after 12.826 s. Both finish with a 25-second-old reading.

   Each dot marks a shore receipt. The initial gap represents time with no
   reading on screen, and the long final ramp reflects aging after the last
   sample even though zero packets were lost.

.. video:: freshness-packets.mp4
   :width: 100%
   :align: center

``ObservatoryUdp``, run 0. The first two readings wait at the buoy. The
third leaves for shore as soon as the acoustic frame finishes arriving.

Three quantities to keep separate
---------------------------------

:ned:`MarineObservationSource` timestamps each reading. In the UDP run
:ned:`MarineObservationGateway` may keep it at the buoy. At shore
:ned:`MarineObservationSink` records its arrival. For one reading, mark those
two endpoints on a time axis. Then follow the display until a newer reading
arrives. The length of that second interval matters even if every packet
arrived on time.

* **Delivery delay** belongs to an individual observation :math:`i`:
  :math:`D_i = t_{\text{arr},i}^{(1)} - t_{\text{gen},i}`, measured from
  generation to its *first* receipt at shore. Duplicate copies arriving later
  cannot improve :math:`D_i`.
* **Deadline success** evaluates the set of observations whose deadlines have
  elapsed, counting record :math:`i` as timely when
  :math:`D_i \le 10\text{ s}`. Missing and late readings both fail the target,
  but they have different root causes. Observations generated too close to the
  end of the simulation still have time remaining and must be excluded from the
  denominator until their deadlines expire.
* **Age of Information (AoI)** describes the shore display at any instant
  :math:`t`. Let
  :math:`t_{\text{gen}}^{\text{latest}}(t) = \max\{t_{\text{gen},i} : t_{\text{arr},i} \le t\}`
  be the generation time of the freshest reading received by time :math:`t`.
  The instantaneous age follows a sawtooth waveform:

  .. math::

     \Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)

  Between fresh arrivals, :math:`\Delta(t)` grows linearly at unit slope
  (:math:`d\Delta/dt = 1`). When a newer observation arrives, :math:`\Delta(t)`
  drops abruptly by the difference between the new and previous generation
  timestamps; an older reading arriving out of order cannot rejuvenate the
  display. Before the very first receipt, :math:`\Delta(t)` is undefined, so
  always report the valid coverage duration alongside any time-averaged age.

Setting up the comparison
-------------------------

In both runs, a seabed instrument transmits measurements over the same acoustic
link to the surface, where buoy service opens at 8 s. On the wired path, the
buoy forwards a UDP datagram directly to shore. On the radio path, a surface
vessel submits an acknowledged VDE-TER short data request to the coast station,
which forwards the recovered record to shore over UDP.

Both scenarios place recorders at the original generation point and at the
final shore application—deliberately excluding the local VDE-TER service
acknowledgment from the end-to-end measurement pair. The common workload
configuration is shared across both paths:

.. literalinclude:: ../../observatory-workload.ini
   :language: ini
   :lines: 5-17

The salinity sensor transmits at 1, 6, and 11 s. Each 11-byte application
payload expands to 34 bytes with its observation header, and the recorder logs
the raw record bytes so the analyzer can distinguish identical salinity values
and verify payload integrity end to end.

Reading the first drop in the plot
----------------------------------

On the wired path, the reading sampled at 1 s reaches shore at roughly 8 s,
initializing the displayed age at Δ ≈ 7 s. Just 1 s
later, the reading sampled at 6 s arrives. Immediately prior to that arrival,
the displayed value was 8 s old; afterward it is 3 s old. That 5 s vertical
drop equals the spacing between generation timestamps (6 − 1 = 5 s),
even though only 1 s separated the two arrivals at shore.

On the VDE-TER path, the first receipt does not arrive until 12.825853 s—a
delivery delay of 11.825853 s that misses the 10 s deadline. The second reading
arrives at 15.705841 s (just inside its 16 s deadline), and the third arrives
at 17.305841 s. From that point onward, both displays hold the 11 s sample and
finish the 36 s analysis horizon in exact agreement at
:math:`\Delta(36) = 36 - 11 = 25\text{ s}`. Comparing only the final age would
completely conceal the operator's delay penalty during the first 17 s.

Changing the sampling cadence
-----------------------------

Two additional workloads vary cadence and payload size while keeping the path
comparison controlled: the aquaculture workload sends four dissolved-oxygen
readings 4 s apart, and the offshore survey sends two temperature readings 8 s
apart. Compare wired UDP against VDE-TER within each workload so the
application input stays identical.

.. list-table:: Distinct receipts within ten seconds, seed set 0
   :header-rows: 1

   * - Workload
     - Generated
     - Wired UDP
     - VDE-TER
     - Missing on either path
   * - Salinity
     - 3
     - 3
     - 2
     - 0
   * - Dissolved oxygen
     - 4
     - 4
     - 2
     - 0
   * - Temperature
     - 2
     - 2
     - 1
     - 0

Across the six runs, each path carries nine offered observations with zero
losses, yet four arrive late over VDE-TER. Because timeliness depends on how
sampling times align with the 8 s service opening and radio schedule, shifting
the first sample relative to the window can immediately alter the deadline
counts.

Reproducing the measurements
----------------------------

Follow the :doc:`build instructions </install>` through the debug build.
Start in the ARDORA root in the same shell. Each recorder
configuration runs to 36.001 s so the analyzer can close the common horizon
cleanly at 36 s:

.. code-block:: sh

   result_dir=$(mktemp -d)
   for workload in Observatory Aquaculture OffshoreSurvey; do
       for bearer in Udp VdeTer; do
           folder=showcases/maritimegateway
           if [ "$bearer" = VdeTer ]; then folder=showcases/maritimegatewayvde; fi
           config="Recorded$workload$bearer"
           capture="$result_dir/$config.csv"
           (cd "$folder" && ardora --debug -u Cmdenv -f recorded-surface-observatory.ini \
               -c "$config" -r 0 --result-dir="$result_dir" \
               "--*.recorder.outputFile=\"$capture\"") || exit 1
           python3 examples/maritimegateway/scripts/observation_freshness.py \
               "$capture" --start 0 --horizon 36 --deadline 10 || exit 1
       done
   done

With Matplotlib installed, regenerate the age plot from the captured CSV files:

.. code-block:: sh

   python3 showcases/maritimegateway/freshness/plot.py "$result_dir" age.svg

.. figure:: receipts-by-port.svg
   :width: 100%
   :alt: Both runs complete three radio requests. Only the run with a listening UDP port delivers three readings to shore.

   Follow the two branches in ``RecordedObservatoryVdeTer`` and
   ``RecordedUnboundShorePort``, run 0. Changing the port on the last hop affects
   only the lower branch.

**Diagnose a failed last hop.** Run ``RecordedUnboundShorePort`` from the
VDE-TER recorder file with the same analyzer flags. The UDP bridge forwards to
a port with no listening application, yielding three successful radio
completions, three missing readings, and an undefined display age throughout.
The :doc:`bulk transfer experiment <../../../maritimegatewayvde/doc/index>`
applies a similar control to separate an incomplete object from an expired one.
