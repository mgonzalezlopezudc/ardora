Where does a coastal observatory lose time?
===========================================

The shore display shows all eight temperature readings. You repeat the
experiment and get all eight again. This time the average reading takes
**13 seconds** to arrive. In the first run it took less than one.

Check the buoy at 20 s, just as its Ethernet service window opens. How many
readings are already waiting? Follow the same identifiers through four
ARDORA configurations to separate time spent waiting from losses on the
acoustic link. Then let one sensor move along a charted route.

.. figure:: media/qtenv-maritimegateway.png
   :align: center
   :width: 82%
   :alt: Survey track, fixed sensor and buoy with an Ethernet link to shore.

   ``ChartedMobility`` at initialization in Qtenv. The black line shows the
   wired shore link, and the orange polyline traces the underwater survey
   route.

.. video:: maritimegateway-packets.mp4
   :width: 100%
   :align: center

``DirectPathUdp``, run 0. Follow two rounds of reports from the survey
vehicle and the fixed sensor. The buoy sends each report on to shore over
Ethernet.

:ned:`MarineObservationSource` numbers the readings at each instrument.
:ned:`MarineObservationGateway` receives them at the buoy, queues them and
sends new datagrams to :ned:`MarineObservationSink` at shore. Pick one source
and sequence number. Compare its sampling time, its arrival and departure at
the buoy, and its receipt at shore. A long stay at the buoy points to the
surface service. A reading missing on arrival there calls for a look
underwater.

Keeping a ledger at the buoy
----------------------------

The buoy can finish receiving an acoustic frame while the link to shore is
closed. It stores the observation until the link opens. How old will the
reading be by then?

For each reading, record when the sensor took it (:math:`t_{\text{gen}}`),
when the buoy received it (:math:`t_{\text{buoy}}`), when the gateway sent
it on (:math:`t_{\text{sub}}`) and when shore received it
(:math:`t_{\text{shore}}`). The three intervals add up to its age at
shore.

.. math::

   D_{\text{e2e}} =
   \underbrace{(t_{\text{buoy}} - t_{\text{gen}})}_{\text{acoustic access, tx \& flight}} +
   \underbrace{(t_{\text{sub}} - t_{\text{buoy}})}_{\text{gateway queueing}} +
   \underbrace{(t_{\text{shore}} - t_{\text{sub}})}_{\text{shore hop}}

**Check the counts before averaging delays.** If the queue starts empty,
every observation it admits must have left for shore, been dropped or
still be waiting.

.. math::

   Q(t) = N_{\text{admit}}(t) - N_{\text{served}}(t) - N_{\text{drop}}(t)

In the contention run no readings reach the buoy. Opening the surface link
earlier cannot help. Leave the mean delay undefined because a zero would
imply instant delivery. In the successful runs, the records file shows
that the readings spent nearly all of the extra 12 s in the gateway queue.

Setting up the observatory
--------------------------

Of the five hosts, only ``survey`` (source 42) and ``sensor`` (source 43)
take measurements. The surface vessel marks a position on the chart. The
buoy has an acoustic interface for the instruments and an Ethernet
interface for shore. An IP configurator assigns addresses on both subnets.

Each instrument sends four temperature readings five seconds apart. The
payload bytes are identical, so track each reading by its *(source ID,
sequence number)* pair. Sequence 0 from source 42 and sequence 0 from
source 43 are separate observations.

At the buoy, :ned:`MarineObservationGateway` receives the UDP datagram and
checks the observation. If there is room for both the entry and its bytes,
the gateway adds it to a first-in, first-out queue. A separate socket
sends a new datagram on the shore subnet when the service window opens. An
ordinary IP router would forward the datagram immediately.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 92-106

Reconstructing the first service window
---------------------------------------

In ``DirectPathUdp``, the first instrument begins transmitting at 2 s and the
second at 4 s. Because both acoustic paths have equal slant range, propagation
preserves their 2 s separation at the buoy. In ``ContendedAcoustic``, the
second instrument instead starts at 2.2 s. With no random per-report jitter to
break phase lock, that 0.2 s offset repeats every five seconds so the second
equal-power frame consistently collides with the first while reception is still
underway.

``BufferedSurface`` restores the 2 s spacing but holds the surface service
window closed until 20 s. Because the final reports leave at 17 s and 19 s and
take just under 1 s to reach the buoy, all eight observations arrive before the
window opens. The queue holds up to 8 entries and 2,048 bytes. Larger payloads
can fill the queue before the eighth entry arrives.

With one submission per second starting at 20 s, the eight observations depart
at :math:`t_{\text{sub}} \in \{20, 21, \dots, 27\}\text{ s}` (mean
:math:`\bar{t}_{\text{sub}} = 23.5\text{ s}`), while their generation times
average :math:`\bar{t}_{\text{gen}} = 10.5\text{ s}`. Arrival order and service
rate alone therefore predict the mean end-to-end delay at shore:

.. math::

   \bar{D}_{\text{e2e}} \approx \bar{t}_{\text{sub}} - \bar{t}_{\text{gen}}
   = 23.5\text{ s} - 10.5\text{ s} = 13.0\text{ s}

Reduce the queue to four entries. If the mean age falls, check how many
readings the buoy turned away. Only the surviving readings contribute to
that mean.

Inspecting an observation packet in Qtenv
-----------------------------------------

Run ``DirectPathUdp`` in Qtenv to ``2.15 s`` to observe the first acoustic
observation crossing the charted bay from ``survey`` to ``buoy``:

.. figure:: media/qtenv-gateway-packet.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of DirectPathUdp at 2.15 s showing (WirelessSignal)observation departing survey (10.1.0.1:1000) toward buoy and overheard by sensor.

   Live Qtenv view of ``DirectPathUdp`` at ``2.15 s``. Event ``#10`` at
   ``2.000 s`` transmits ``(WirelessSignal)observation`` from ``survey``
   (``10.1.0.1:1000``) across ``acousticMedium``; both ``buoy`` and the fixed
   ``sensor`` receive the physical signal, while only ``buoy`` delivers it up
   to :ned:`MarineObservationGateway`.

Open ``observation`` in Qtenv and find the 23-byte Version 1 marine
observation header inside the UDP payload. Check ``sourceId`` (``42`` for
``survey``, ``43`` for ``sensor``), ``sequence`` (``0``), creation time
(``2.000 s``) and payload length. After ``buoy`` accepts the record, look
for a new Ethernet/UDP packet from ``buoy`` to ``shore``. It should carry
the same ``(sourceId, sequence)`` and creation time.

Running the showcase
--------------------

Run from
``showcases/maritimegateway``:

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in DirectPathUdp ContendedAcoustic BufferedSurface ChartedMobility; do
       ardora -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
   done
   python3 analyze_gateway.py "$result_dir" --plot "$result_dir/comparison.png" \
       --records "$result_dir/records.csv" > "$result_dir/metrics.csv"

Open ``ChartedMobility`` in Qtenv to inspect the static survey track overlay,
or run ``ardora -u Cmdenv -f survey-collection.ini`` to explore the separate
sensor-to-survey-vehicle collection scenario.

Results
-------

.. figure:: figures/comparison.png
   :align: center
   :width: 100%
   :alt: Contention prevents delivery and buffering adds about 12 s of queueing.

   Five runs per configuration. Only delivered records contribute to the delay
   breakdown; at this scale the wired Ethernet hop is too brief to resolve.

``DirectPathUdp``, ``BufferedSurface``, and ``ChartedMobility`` each deliver
all eight offered observations. In ``ContendedAcoustic``, equal-power acoustic
frames overlap at the buoy and zero observations reach shore. In
``BufferedSurface``, the buoy holds all eight readings until the window opens
at 20 s. Mean end-to-end delay rises from 0.971 s to 13.000 s, as predicted.

See the :download:`README <../README.md>` for configuration overrides
and recorded metrics.
The :download:`coastal observatory <../SurfaceObservatory.md>` comparison
evaluates the same workloads over separate wired UDP and VDE-TER shore paths.
