.. _marine-observations-and-gateways:
.. _ug:cha:observations:

37. Surface gateways and protocol interworking
==============================================

.. image:: ../chapter-art/users-guide/ch-observations.webp
   :class: chapter-art
   :width: 100%
   :alt: Among mussel rafts, a buoy receives a sensor reading through its submerged acoustic modem and radios it to a coastal laboratory.

After the survey, a buoy has eight records to send. The underwater
modem is idle. The radio to shore is idle too. Can the buoy still
have work waiting?

Draw a box around the buoy. A frame arrives at a transducer, a
datagram reaches a local socket, and an application decides whether
to accept a record. Only then can another interface carry the data
towards shore. Each step has its own queue or decision. A line drawn
from sensor to laboratory hides them all.

.. figure:: maritime/qtenv-maritimegateway.png
   :width: 88%
   :alt: Underwater sources send readings to a surface gateway with a link to shore.

   The charted coastal observatory in Qtenv (``showcases/maritimegateway``).
   Inspect the receiving interface and the gateway application separately.
   A record can wait inside the buoy while both interfaces are idle.

Where the packet ends
---------------------

Consider source 42, reporting through the buoy. The sensor addresses a UDP
datagram to the buoy. There a process extracts the observation and
prepares another datagram for the station ashore. On this second hop
the buoy is itself a sender. It can submit
the record immediately, keep it until a service opportunity or drop it
when a local limit is reached.

Keep four columns in your notebook. Enter the sampling time, admission
at the buoy, submission by the buoy and receipt at shore. An empty
column tells you where to inspect the trace next. Never fill it in
from the following row just because the two measurements have the same
temperature.

Arrival rate and service rate
-----------------------------

Can a larger queue solve a slow uplink? Suppose a reading arrives
every 3 s and the gateway can submit one every 5 s. Over each 15 s
cycle five arrive and at most three leave in steady operation. With
no expiry or drops the backlog grows by two per cycle. More storage
buys time during a short outage. For sustained traffic you must also
reduce the offered load or increase the service rate.

Now impose a two-second age limit. Suppose the first sample is taken
at 1 s, each reading takes 0.1935 s to reach the buoy and the first
leaves at 1.1935 s. The next sample is taken at 4 s and expires at
6 s. The next transmission opportunity is at 6.1935 s, when that
sample would already be 2.1935 s old. Even an infinite buffer would
lose this reading. When can the third one leave?

In :doc:`Step 2 </tutorials/maritime/doc/index>` the gateway measures
the five-second spacing from its last **submission**. Removing an
expired reading consumes no turn. When the third reading arrives
at 7.1935 s, the gateway can send it immediately.

An observation network in ARDORA
--------------------------------

Open ``examples/maritimegateway``. Start at the source and follow
``(sourceId, sequence)`` through the gateway to the sink. A packet
identifier from the first UDP hop ends at the gateway. The observation
identifier survives the next submission.

Size and pace the gateway queue
-------------------------------

Whenever an observation crosses from one link technology to another, check its
**wire-size budget**. The version 1 observation header occupies **23 bytes**
on each of these paths.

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

A Coruña — Finish the temperature log
--------------------------------------

Return to the single-instrument run. E4CO takes its sample at 286 s.
We accounted for 39 ms of propagation in :doc:`the acoustic link budget <acoustic-loss>`.
The 92-byte frame and 96-bit physical header total 832 bits.
At 1,000 bit/s, sending them takes 832 ms. Add the 100 ms preamble
and the ship finishes receiving at 286.971 s. It can now submit the
reading for radio transmission. When should the laboratory expect it?

.. video:: /showcases/underwater/coruna/doc/coruna-telemetry.mp4
   :width: 100%
   :playsinline:
   :alt: A temperature reading crosses to the ship by sound and waits for a VDE transmission opportunity to the harbour.

At **0:24** pause the clip as the vessel passes the instrument.
The radio starts at 293.973 s. The shore application receives the
sample about 26 ms later. Add the four intervals on the same clock.

.. math::

   0.039 + 0.932 + 7.002 + 0.026 = 7.999\ \mathrm{s}.

At **0:44** the ship is farther away. The next reading still
arrives in only 1.333 s. Which interval shrank? Compare the
:doc:`five records </showcases/underwater/coruna/doc/index>`.
Sound travel grows from 39 to 264 ms, but the wait for a radio
slot falls from 7.002 s to just 111 ms.

At **1:06** look for a successful radio exchange with no delivery
to the laboratory. The bridge sends to UDP port 3001 while the
application listens on 3000. No increase in transmit power can
change the destination port.

Chart © Instituto Hidrográfico de la Marina. Noncommercial use only.
Unsuitable for navigation.

Diagnose a silent station
--------------------------

From a release environment at the ARDORA root, compare the three
configurations on the same measurement boundary.

.. code-block:: bash

   cd showcases/maritimegateway
   runs=$(mktemp -d)
   for c in DirectPathUdp ContendedAcoustic BufferedSurface; do
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs/$c" || break
       grep -E ' (accepted|expiredInQueue|submitted|unique) ' "$runs/$c"/*.sca
   done

In run 0 the direct and buffered cases each admit eight readings and
deliver eight. The contended case admits zero and delivers zero. Could
you rescue the latter by adding queue space at the buoy? Nothing entered
that queue. Check the first hop. Conversely, eight deliveries in both
successful cases tell you little about how long a record waited.

For a separate admission exercise, give the store 100 free bytes and
one free record slot. A payload of 90 bytes needs 113 with the observation
header. The byte limit wins. Reducing the payload to 77 bytes removes
that particular obstacle. In :doc:`Chapter 38 <representation>` we ask which pieces
of information those extra bytes must preserve.

Follow the reading beyond the gateway
-------------------------------------

.. _observation-identity-and-age:
.. _sampling-and-reporting:
.. _when-a-station-misses-a-change:

:doc:`Keep the identity, units and sampling time with the value <representation>`.

.. _which-record-goes-next-and-which-link-carries-it:
.. _trace-a-multi-bearer-decision-to-shore:
.. _forward-through-an-underwater-relay-and-store-between-contacts:

:doc:`Choose a link for the next reading and trace it to shore <selection>`.

.. _which-reading-is-freshest-and-which-link-should-carry-it:

:doc:`Measure how long the operator can use each reading <freshness>`.

.. _when-two-successful-transfers-deliver-no-object:

:doc:`Determine what a sender can prove about delivery <confirmation>`.
