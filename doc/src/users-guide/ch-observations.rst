.. _ug:cha:observations:

Marine observations and gateways
================================

.. image:: ../chapter-art/users-guide/ch-observations.webp
   :class: chapter-art
   :width: 100%
   :alt: Among mussel rafts, a buoy receives a sensor reading through its submerged acoustic modem and radios it to a coastal laboratory.

The sensor takes three temperature readings. The water stays at exactly the
same temperature. The buoy retries one packet. Four identical values turn
up at shore.

Count distinct values and you get one. Count packets and you get four. The
operator needs three entries in the archive.

**Give each measurement an identity.** Carry it and the sampling time
through every change of packet format.

Observation identity and age
-----------------------------

Give each instrument a source identifier and number its readings in
order. If source 42 sends sequences 0, 1, 1 and 2, the shore archive
contains **three distinct observations**. Both copies of sequence 1
refer to the same measurement. Sequence 1 from source 43 would be a
fourth observation.

Keep the original creation time with the pair. Even if a buoy sends
a new packet for the final hop, time already spent underwater counts
towards the age of the sample.

Keep two questions apart. An oceanographer reconstructing yesterday's
temperature curve may want every missing sample. An operator deciding
whether to dispatch a vehicle wants the latest usable reading now.
A late packet can improve the historical record without changing
what the operator sees.

Which reading is freshest, and which link should carry it?
----------------------------------------------------------

1. **At shore, track the freshest reading from each source.** Suppose a
   sample taken at 7 s arrives at 10 s. At 11 s a delayed sample taken
   at 4 s arrives. You have received two readings, but the freshest one
   is still the 7 s sample. Its **Age of Information (AoI)** at 11 s
   is 11 − 7 = 4 s.

   In general, :math:`\Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)`.
   Age grows by one second per second until a fresher reading arrives.
   It then drops to that reading's delivery delay. This produces the
   sawtooth below. Before the first sample arrives, the receiver
   has no sample age to report.

   .. figure:: maritime/display-age.svg
      :width: 100%
      :alt: Age rises from 3 s at time 10 to 6 s just before time 13. A late observation at 11 changes nothing. A fresh arrival at 13 drops the age to 2 s.

      At 11 s the newly arrived sample is seven seconds old. The
      display already has one only four seconds old. At 13 s a sample
      taken at 11 s arrives, so the age falls to two seconds.

2. **At the sender, compare the available links.** Each delivery option
   is called a *bearer*. For example, a sensor might send the same
   reading by sound or light. With a deadline in force, exclude any
   bearer whose predicted arrival is at or after the deadline.

   For each remaining bearer :math:`i`, divide its estimated delivery
   probability :math:`\hat{p}_i` by its estimated delay :math:`\hat{D}_i`
   or energy per attempt :math:`\hat{E}_i`. The two formulas use a
   minimum denominator of one simulation tick or the configured energy
   floor, respectively.

   .. math::

      U_i^{\text{delay}} = \frac{\hat{p}_i}{\max(\hat{D}_i, \delta_{\text{tick}})},
      \qquad
      U_i^{\text{energy}} = \frac{\hat{p}_i}{\max(\hat{E}_i, E_{\text{floor}})}

   A higher score is better. To avoid switching on small differences,
   set ``bearerSwitchMargin``. With a margin of 0.1 and a current score
   of 1.0, a challenger scoring 1.1 ties the switching threshold.
   The sender keeps its current bearer if it is still eligible. A score
   of 1.11 clears the threshold.

   Compare scores only within the same metric. A score per second
   and a score per joule answer different questions. The worked
   example below uses the same two links for both decisions.

Arrival rate and service rate
-----------------------------

Can a larger queue solve a slow uplink? Suppose a reading arrives
every 3 s and the gateway can submit one every 5 s. Over each 15 s
cycle five arrive and at most three leave in steady operation. With
no expiry or drops the backlog grows by two per cycle. More storage
buys time during a short outage. For sustained traffic you must also
reduce the offered load or increase the service rate.

An observation network in ARDORA
--------------------------------

Open ``examples/maritimegateway``. Start at the source and follow
``(sourceId, sequence)`` through the gateway to the sink. A packet
identifier from the first UDP hop ends at the gateway. The observation
identifier survives the next submission.

Sampling and reporting
~~~~~~~~~~~~~~~~~~~~~~

:ned:`MarineObservationSource` can send a periodic synthetic payload
or read a time series from a CSV file. Compare ``NumericEverySample``
and ``NumericThreshold`` in ``numeric-workload.ini``. Both use the same
absolute sampling times (``timeNs``) and temperatures (``valueC``).

.. admonition:: A temperature that rises by 0.4 °C per sample

   The source reports 12.0 °C. With a change threshold of 1.0 °C,
   the next values, 12.4 and 12.8 °C, stay below the threshold.
   At 13.2 °C the source reports again. The reference is still
   **12.0 °C**, the last value that generated a report.

   What if the temperature stays steady? Set ``maxSilence`` to
   request a heartbeat when the next sample arrives after a long
   silence. The source evaluates the limit when it reads a sample.
   An empty input stream produces no heartbeat.

To share the framing cost across samples, set a positive
``maxBatchItems`` and bound the wait with ``maxBatchWait``. Match
the limits on :ned:`MarineObservationSink`. Each item retains its
sequence number and creation time. The first item may already be
old before the batch leaves the sensor. Inspect the sink's history
and age limits for individual items alongside the batch count.

.. figure:: maritime/qtenv-maritimegateway.png
   :width: 88%
   :alt: Underwater sources send readings to a surface gateway with a link to shore.

   The charted coastal observatory in Qtenv (``showcases/maritimegateway``).
   Always inspect the buoy's receiving interface and its surface-facing gateway
   application separately: a queued record can sit inside the buoy while both
   radios look completely idle.

Size and pace the gateway queue
-------------------------------

Whenever an observation crosses from one link technology to another, check its
**wire-size budget**. The version 1 observation header occupies **23 bytes**:

* On a 256-byte IPv4 path, subtracting 20 bytes (IPv4) and 8 bytes (UDP) leaves
  **205 bytes** of application payload after the 23-byte observation header.
* On the VDE-TER short service in ``examples/maritimegatewayvde``, the service
  accepts 217 application bytes *including* the 23-byte header, leaving only
  **194 bytes** of payload.

For example, a 200-byte payload fits the acoustic path but exceeds the
short service's limit by 6 bytes. Check the smallest payload allowance
along the route before increasing the queue size.

:ned:`MarineObservationGateway` receives UDP datagrams locally and sends
new ones on the surface subnet. Bind the input and output addresses to
their respective interfaces. Both ``queueCapacity`` (records) and
``queueByteCapacity`` (bytes) limit admission. ``serviceInterval`` sets
the spacing between submissions.

A positive ``maxRecordAge`` measures age from the original sample time.
A reading taken at 4 s with a 2 s limit expires **at 6 s**, even if
the buoy received it only moments earlier. The basic gateway's default
of ``-1s`` disables age checks.

Run ``DirectPathUdp``, ``ContendedAcoustic`` and ``BufferedSurface`` in
``showcases/maritimegateway``. An empty queue has several explanations.

* Check ``ingress`` first. Did any datagrams reach the gateway?
* Check ``expiredOnArrival`` and ``overflow``. Could the gateway admit them?
* Compare ``expiredInQueue`` with ``submitted``. Did the records leave
  before their deadlines? Check the shore sink separately for delivery.

Connect different underwater and surface services
-------------------------------------------------

.. figure:: maritime/observatory-scenario.svg
   :width: 100%
   :align: center
   :alt: End-to-end marine observatory scenario from seabed source (id=42) and underwater relays (DBR, JANUS, optical) into a surface gateway buoy ranking UDP, VDE-TER, VDE-SAT, and BPv7 DTN bearers toward a shore sink.

   Follow source 42 from the seabed to shore. Each transmission
   can acquire a different network header. To recognize a retry
   after the change of link, find the identifier inside the record.

When you change the input to a gateway, check where the observation's
clock starts. These examples illustrate three different questions.

* **Did the channel change delivery?** Compare ``PairedDirect`` and
  ``ImportedChannel`` in ``showcases/maritimegatewayimport`` before
  changing the queue settings.
* **When did the observation begin?** In ``JanusObservation`` in
  ``showcases/maritimegatewayjanus``, the buoy creates an observation
  when it receives a valid JANUS message. Its age excludes the time
  the acoustic message spent reaching the buoy.
* **How far did the data get?** In ``VdeTer`` in
  ``showcases/maritimegatewayvde``, the vessel sends a short terrestrial
  VDE message. The coast station forwards the reading over UDP. The
  shore application must still receive that datagram.

When two successful transfers deliver no object
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Open ``bulk-observatory.ini`` in ``showcases/maritimegatewayvde``.
:ned:`MarineBulkObservationSource` splits a 320-byte object across two
segments. :ned:`MarineBulkObservationSink` needs both segments and a
valid checksum before the deadline.

Use ``-f bulk-observatory.ini`` and run number 0 for each configuration.
The ship reports ``completedSuccess = 2`` in all three runs. Check the
shore application to see which run produced a complete object.

.. list-table:: Same sender count, three different shore outcomes (``bulk-observatory.ini``)
   :header-rows: 1
   :widths: 28 18 54

   * - Configuration
     - Ship ``completedSuccess``
     - Outcome at ``shore.app[0]``
   * - ``BulkTer``
     - 2
     - ``completedObjects = 1``, ``completedObjectBytes = 320`` (complete object)
   * - ``BulkTerShoreExpiry``
     - 2
     - ``expiredObjects = 1``, ``expiredSegments = 1`` (12 s age limit exceeded)
   * - ``BulkTerUnboundShorePort``
     - 2
     - Neither completion nor expiry (bridge sent to unbound UDP port 3001)

Which record goes next, and which link carries it?
--------------------------------------------------

The gateway makes two decisions. First it chooses a queued record.
Then it compares the services that could carry that record.

.. figure:: maritime/gateway-queue-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel compares wire-size payload budgets across 256 B acoustic IPv4 and 217 B VDE-TER short links. Bottom panel shows gateway queue admission, EDF/oldest-first record picking, bearer readiness filtering, and utility ranking.

   Cross-link wire-size budget (top) and the two-stage decision pipeline inside
   :ned:`MarineMultiBearerGateway` and :ned:`MarineSatMultiBearerGateway`
   (bottom). Always check the narrowest payload limit along the route before
   tuning queue sizes or bearer scores.

On :ned:`MarineMultiBearerGateway`, set ``exactRecordSelection = true``
to compare UDP and terrestrial VDE (VDE-TER) for the same record.
By default, the oldest queue entry goes first. With a positive
``maxRecordAge``, you can set ``udpOldestFirstInterval`` to 2 or more.
For example, 3 gives the first two turns to the earliest deadlines
and the third to the record waiting longest. Arrival order breaks
ties. Set the interval to 0 for first-in, first-out service.

To see how ranking works with just two links, start at the sensor.
Give :ned:`MarineObservationSource` separate acoustic and optical IPv4
interfaces and destinations. Configure an optical availability window,
then supply these estimates.

.. code-block:: ini

   *.source.app[0].bearerSelectionMode = "adaptive"
   *.source.app[0].bearerUtilityMetric = "delay"
   *.source.app[0].adaptiveRecordAge = 10s
   *.source.app[0].acousticDeliveryProbability = 0.9
   *.source.app[0].acousticEstimatedDelay = 2s
   *.source.app[0].acousticAttemptEnergy = 1J
   *.source.app[0].opticalDeliveryProbability = 0.8
   *.source.app[0].opticalEstimatedDelay = 1s
   *.source.app[0].opticalAttemptEnergy = 0.2J

Which link wins if both are available? Sound has the higher estimated
delivery probability, 0.9 versus 0.8. Light takes less time and energy.

* With ``bearerUtilityMetric = "delay"``, divide probability by delay.
  Sound scores 0.9 / 2 = 0.45 per second. Light scores
  0.8 / 1 = 0.80 per second.
* With ``bearerUtilityMetric = "energy"``, divide probability by energy
  per attempt, subject to ``bearerEnergyFloor``. With the floor below
  both estimates, sound scores 0.90 per joule and light scores 4.00.

.. list-table:: Compare the two links across each row
   :header-rows: 1

   * - Goal
     - Sound
     - Light
     - Higher score
   * - Probability of delivery in one attempt
     - 0.90
     - 0.80
     - Sound
   * - Delivery probability per second
     - 0.45
     - 0.80
     - Light
   * - Delivery probability per joule
     - 0.90
     - 4.00
     - Light

A score of 4 per joule is possible because an attempt costs only
0.2 J. It is a rate, so it can exceed one. These inputs are estimates.
The source requires all six values even if you only use one metric.
The bulk source supports legacy selection only.

Now suppose the oldest sample in a batch is 9 s old. With a 10 s
age limit, even the faster link would arrive exactly at the deadline.
Neither qualifies. With ``adaptiveRecordAge = 0s``, the source skips
that deadline check.

Trace a multi-bearer decision to shore
--------------------------------------

At the gateway, enable ``exactRecordSelection = true`` and
``bearerSelectionMode = "adaptive"``. Supply probability, delay and energy
estimates for ``udp`` and ``ter``. On :ned:`MarineSatMultiBearerGateway`,
add the ``sat`` estimates for satellite VDE (VDE-SAT).

The satellite socket must be bound and idle, with room in its submission
history. A full history can temporarily rule out satellite service while
other links remain available. A duplicate matching a live satellite entry
is discarded before ranking and consumes no service interval. Configure
a positive history limit and record lifetime.

In ``showcases/maritimegatewayvde/adaptive``, start with ``ShoreSat``
for one satellite transfer. Then run ``WeightedEnergy`` to see what
happens when a second reading arrives while the first is in flight.
Read the ``ready_mask`` column of the gateway's ``handoff`` rows. Add
1 for UDP, 2 for terrestrial VDE and 4 for satellite VDE. A value of
7 means all three are locally ready. The deadline check comes next.

.. figure:: maritime/qtenv-adaptive.png
   :width: 74%
   :alt: Qtenv canvas of the adaptive multi-bearer showcase combining underwater sensor, surface buoy gateway, coastal station, and satellite.

   ``ShoreSat`` in ``showcases/maritimegatewayvde/adaptive`` opened in Qtenv,
   showing the multi-bearer coastal and satellite topology.

.. figure:: maritime/sequence.svg
   :width: 100%
   :alt: Shared simulation-time axis showing Record 42/0 on VDE-SAT arriving at shore at 96.421 s while Record 42/1 on VDE-TER overtakes it at 66.053 s, 30.368 s earlier, even though both sockets assign request ID 1.

   In ``WeightedEnergy`` (run 0), the satellite request for record 42/0
   stays open from 64.000 s to 101.192 s. Record 42/1 takes terrestrial
   VDE at 66.001 s and reaches shore 30.368 s ahead of 42/0. Each socket
   assigns request ID 1 independently.

Follow source 42 in ``WeightedEnergy.csv``. The time scale is
``scale_exp = -12``, so divide ``time_ticks`` by a trillion for seconds.

1. At **64 s**, the gateway chooses satellite service for sequence 0.
   The readiness mask is 7. The satellite socket assigns request ID 1.
2. At **66.001 s**, sequence 1 finds the satellite busy. The mask is
   now 3, leaving UDP and terrestrial VDE. The gateway chooses terrestrial
   VDE. Its socket also assigns request ID 1.
3. At **66.053 s**, shore receives sequence 1. The terrestrial service
   reports completion later, at **66.266 s**.
4. At **96.421 s**, shore finally receives sequence 0. By then sequences
   2 and 3 have also arrived. Count all four deliveries, but keep
   sequence 3 on the display because it has the latest creation time.

To match ``handoff`` with ``completion``, use ``(bearer, request_id)``
within the socket's lifetime. To find the corresponding ``receipt``,
use ``(source_id, sequence)``. A request ID alone would pair two
different readings. If you collect these events directly, copy the
fields you need while the signal is being delivered.

Forward through an underwater relay and store between contacts
--------------------------------------------------------------

With depth-based routing (DBR), a seabed instrument sends a reading towards
the surface via shallower relays. Place :ned:`MarineDbrObservationForwarder`
at the source. Inside the buoy connect the DBR sink’s ``observationOut`` gate
to ``observationIn`` on :ned:`MarineDbrObservationAdapter`.

Point ``gatewayModule`` at the local observation gateway and bind its IPv4
address. Match the sink’s ``maxAge`` to the gateway’s ``maxRecordAge``. The
adapter keeps the original sampling time, so waiting underwater uses part of
the time the gateway has left. Compare ``DbrLive``, ``NoRelay`` and ``NoFix``
in ``showcases/scheduledobservation``. All three offer the same four readings.

If the link to shore opens only occasionally, use
:ned:`MarineDtnMultiBearerGateway` with :ned:`MarineDtnObservationSink`.
The gateway supports legacy preferences and adaptive ranking. For
the adaptive case, follow Step 4 of the
:doc:`tutorial </tutorials/maritime/doc/index>`. Alongside the UDP
and VDE-TER estimates, configure the probability, delay and energy
for delivery through the Bundle Protocol.

Set a positive ``maxRecordAge`` and an explicit ``egressIpv4Mtu``.
Match ``dtnProducerId`` to the local bundle producer and ``dtnDestination``
to the shore service's endpoint ID. Include the 23-byte observation
header in ``maxDtnAduBytes``.

.. tip::

   Follow one record through three events. At ``dtnHandoff`` the gateway
   asks the local agent to store it. At ``dtnAdmitted`` the agent accepts
   it. Check ``unique`` and ``expiredAtDestination`` at shore to find
   out whether it arrived in time. A record can expire while waiting
   for the next contact.

In ``showcases/scheduledobservation``, sequence ``1`` from source ``42`` is
generated on the seabed at ``4.430 s``, arrives at the surface gateway around
``5.685 s``, and reaches shore via scheduled DTN at ``14.002 s``. Measure
age from creation. Starting the clock at the gateway would leave out
the ``1.255 s`` the reading spent underwater.

How long did the operator have a usable reading? In
:doc:`freshness`, take the log of one source, mark the seconds
each reading can serve the operator and compare a cable with
a coastal radio service. Then try the same reasoning on the
:doc:`gateway showcases </showcases/maritime/gateways>`.

When a station misses a change
------------------------------

Run the three stations in ``showcases/livingocean``. In ``Missed``,
station 1 measures a rise from 12 to 16 °C at 10 s. Its report is lost.
The station remembers the value it sent. With a 1 °C threshold it has
no reason to send 16 °C again. The buoy never learns of the rise.

Run ``Lost`` with the same missing packet. This time the sensor sends
every sample. Look for station 1's next reading at 11.2932 s in the
buoy's ``ingress0`` rows. The difference between the two runs is the
reporting policy. In ``Adaptive`` the acquisition times themselves change.

From an activated checkout with SciPy, NumPy and GNU time, run

.. code-block:: bash

   python3 showcases/livingocean/check.py --mode release

Open ``results.json`` in the printed directory. Compare radio joules,
acquisitions, unique shore samples and the fraction of uncovered points.
For oxygen, use ``OxygenGap/quality.csv``. A missing value at the buoy
cannot by itself tell you whether the sensor sampled the water.

Two other examples isolate failures on the path. In
``showcases/oceanaccess``, compare ``Collision`` and ``Separate`` to see
why different departure times can produce identical arrival times.
In ``showcases/oceantransfer``, compare ``Handover`` and ``LostProgress``
to see how a missing bitmap changes which object segments a vehicle
must retransmit after leaving optical range.

To watch the loss in Qtenv, select Fusion and reset its palette. In
``showcases/livingocean`` run ``WatchFront`` and ``WatchMiss`` at 1× zoom.
Pause just before 10 s and follow the first station's sent count and
the buoy's estimate through 11.6 s.

For the scale comparison use ``python3 tests/maritime/maritime.py ocean``
from the repository root. Read ``ocean/devices/results.json`` in the
printed output directory. Both 48-station runs send 192 reports. With
only 24 slots assigned to stations, pairs overlap at the buoy and no
readings reach shore. Check the transmission vectors before attributing
a missing reading to a silent sensor.

For a complete return path, follow the
:doc:`autonomous observatory </showcases/autonomousobservatory/doc/index>`.
Compare the report that triggers a coastal warning with the copy sent
back through the buoy to the seabed station.
