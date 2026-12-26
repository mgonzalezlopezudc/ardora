Can a vessel carry a bundle between disconnected contacts?
==========================================================

Freeze the simulation at 5 s. The ship is beside the sensor and out of
reach of shore. Try again at 25 s. Now the ship can reach shore and the
sensor is behind it. You can deliver a reading on this trip even though
neither picture shows a complete route.

Look inside the ship between those two snapshots. Storage is what joins the
two encounters in a **delay-tolerant network** (DTN).

Follow the observation created at 1 s. The first Bundle Protocol
agent can send it to the relay over UDP at 5 s. The relay stores
the bundle until its own contact opens at 25 s. In ARDORA the
wired point-to-point links stay connected throughout. The contact
plan controls when each agent can submit data. Change the bundle
lifetime and check both stores when the second contact opens.

.. figure:: figures/contact-windows.svg
   :align: center
   :width: 100%
   :alt: The short-lived bundle expires just after 16 s, before the second contact.

   Shading marks the two submission windows. Each trace follows the bundle to
   its next hop; in ``Delivered``, the relay buffers the bundle for nearly 20 s
   before the second contact opens.

.. video:: dtncollection-packets.mp4
   :width: 100%
   :align: center

``CollectionScheduled``, run 0. The two transmissions start 20 s apart. The
relay holds the bundle between contacts even though each link takes less
than 2 ms to carry it.

Building a path in time
-----------------------

Draw two arrows on a time axis. The first takes a reading from the sensor to
the ship. The ship holds it until the second arrow can take it to shore. We
call each chance to send a **contact**.

In :ned:`DtnCollectionApp` the sensor’s endpoint gives its reading to
:ned:`BundleProtocolAgent`. The agent stores a bundle, the unit of data that
can wait between contacts. :ned:`BundleUdpCla` carries that bundle over UDP on
each leg. At the relay, check the store **after** the first contact closes and
**before** the second opens.

Write one contact as :math:`c = (u, v, [t_{\text{start}}, t_{\text{end}}],
R)`. It runs from node :math:`u` to node :math:`v` at nominal rate :math:`R`.
For the bundle to continue to node :math:`w`, it must reach :math:`v` before
the onward opportunity is over.

.. math::

   t_{\text{arr}}(u \to v) \le t_{\text{end}}(v \to w)

This is a necessary timing check. There must also be time to send the bytes. A
bundle that reaches the ship just as the shore contact closes cannot use that
contact, even though it satisfies the inequality. The two contacts may be
hours apart if they come in the right order and the bundle remains valid.

Every bundle also carries an immutable creation timestamp :math:`t_{\text{create}}`
and lifetime :math:`L`, which fix a single network-wide expiration deadline:

.. math::

   t_{\text{exp}} = t_{\text{create}} + L

With creation at :math:`t_{\text{create}} = 1\text{ s}` and a lifetime of
L = 15 s, the last valid tick everywhere in the network is 16 s;
at 16.001 s the bundle's age first exceeds its lifetime. When the relay
receives its copy at 5 s, roughly 11 s of validity remain, so a second contact
opening at 25 s arrives too late regardless of how fast the physical link is.

**Account for the last millisecond.** The contact scheduler counts the 59-byte
encoded bundle. Add 28 bytes for UDP and IPv4 headers and 7 bytes for PPP
framing. The link carries 94 bytes in all. At a link rate of
R = 1 Mbit/s with :math:`t_{\text{prop}} = 1\text{ ms}` of
propagation delay, the hop latency is:

.. math::

   \Delta t_{\text{hop}} = \frac{8 \times 94\text{ B}}{10^6\text{ bit/s}} + 1\text{ ms}
   = 0.752\text{ ms} + 1\text{ ms} = 1.752\text{ ms}

The sink receives the bundle at 25.001752 s, just 1.752 ms after submission
at 25 s. Counting only the single byte of application data would miss almost
all the time spent sending the frame.

What the bundle agent stores
----------------------------

Rather than requiring both hops to operate concurrently, the source, relay, and
receiver each run a Bundle Protocol agent capable of retaining an application
record across disconnections. At the application layer, the bundle is addressed
to a logical service endpoint; on each individual hop, the convergence layer
maps that bundle to a specific UDP peer.

.. figure:: media/qtenv-dtncollection.png
   :align: center
   :width: 82%
   :alt: Qtenv view of the DtnCollection network showing sensor, relay, receiver, and configurator connected by wired PPP links.

   The :ned:`DtnCollection` topology in Qtenv. Both wired PPP links remain in
   place throughout the simulation while the contact windows control when the
   bundle agents may submit traffic.

This separation between physical connectivity and scheduled submission is
central to the model: closing a contact window halts submissions by the bundle
agent while leaving the underlying wire intact. As a result, a packet capture
on the wire alone cannot distinguish an upstream agent that is buffering an
eligible bundle from one that has no data to send.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 31-37

Every copy keeps the bundle’s original creation time and lifetime. If the
source and relay each retain a copy, each can log its own expiry at the same
deadline. Two expiry events can therefore refer to one lost application
record.

Inspecting a store-and-forward bundle in Qtenv
----------------------------------------------

Run ``Delivered`` in Qtenv until ``5.002 s``. When Contact 1 opens, watch
the convergence layer hand the serialized bundle across the first hop.

.. figure:: media/qtenv-dtn-bundle.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Delivered at 5.002 s showing event #13 transmitting bundle from sensor (10.0.0.1:9010) to relay (10.0.0.2:9020) when Contact 1 opens.

   Live Qtenv view of ``Delivered`` at ``5.002 s``. Event ``#13`` at
   ``5.000 s`` sends ``bundle`` from ``sensor`` (``10.0.0.1:9010``) to
   ``relay`` (``10.0.0.2:9020``) over UDP/IPv4/PPP; ``relay`` now holds the
   bundle in storage until Contact 2 opens at ``25.000 s``.

Expand ``bundle`` in Qtenv. Start at the outside and count 7 bytes for PPP, 20
for IPv4 and 8 for UDP. The remaining 59 bytes form the CBOR-encoded BPv7
bundle. In its primary block find the destination endpoint identifier
(``dtn://sink/app``), creation time (``2000 ms`` on the DTN clock, or 1 s of simulation time) and lifetime. The payload
block follows.

Four ways to spend the first contact
------------------------------------

The ``Collection`` experiments hold the workload constant while varying how
much topological and temporal knowledge the forwarding policy can use when the
first contact opens:

* **Static next hop** tells the source which neighbor to use, but gives it no
  visibility into when—or whether—that neighbor will reach the sink.
* **Blind replication** exploits outgoing opportunities without an end-to-end
  feasibility check, allowing multiple copies to compete for scarce contact
  capacity.
* **Spray** (Spray-and-Wait) bounds replication with a finite copy budget—here
  four credits and a two-attempt setting. Bounding copies limits overhead, yet
  still cannot predict whether a future contact will occur before expiration.
* **Scheduled forwarding** consults a directed contact plan and compares the
  next hop's future transmission window against :math:`t_{\text{exp}}` before
  spending the first contact.

Start with the bytes submitted by the source. Two policies that deliver
nothing may use very different amounts of the first contact. Then check peak
storage and expiry at the relay. Finish with the distinct readings delivered
at the sink. Whenever no record has arrived, the age of the latest received
record is undefined over that interval.

Running the showcase
--------------------

Run from ``showcases/dtncollection``:

.. code-block:: sh

   ardora -u Cmdenv -c Delivered -r 0
   ardora -u Cmdenv -c Expired -r 0
   python3 summarize.py 'results/Delivered-#0.sca'
   python3 summarize.py 'results/Expired-#0.sca'

Results
-------

In ``Delivered``, both hops submit the 59-byte bundle and the sink receives it
at 25.001752 s. In ``Expired``, the relay's buffered copy expires before the
second contact opens. The summary script reports expiry counts, store
occupancy, delivery counts, and the interval with a valid age measurement
separately.

Can the source avoid a wasted transmission?
-------------------------------------------

In the ``Collection`` experiments, the first link is always open from 5 to
10 s. Now shift the second contact from 25–30 s to 42–44 s so that the bundle
will expire before the relay can forward it. Which policy can recognize at 5 s
that the transmission is futile?

.. figure:: figures/late.svg
   :width: 100%
   :alt: The first link opens from 5 to 10 seconds. The second opens at 25 seconds or at 42 seconds, after expiry.

   The shaded bars mark submission opportunities; their width represents
   contact duration rather than packet transmission time.

The source creates the bundle at 1 s with a 40 s lifetime. Because the model
evaluates bundle age in whole milliseconds and expires a bundle once its age
strictly exceeds the lifetime, the first expired tick is 41.001 s.

All four policies deliver the on-time offer and miss the late one. Compare
**source submission counts** for the late offer. Static routing, blind
replication and Spray each send once. Scheduled routing checks both contacts
and finds no path that can deliver before 41.001 s. It submits nothing,
saving link capacity and storage at the relay.

.. code-block:: sh

   for policy in Static Blind Spray Scheduled; do
       for suffix in "" Late; do
           c="Collection$policy$suffix"
           ardora --release -u Cmdenv -c "$c" -r 0 || exit 1
           python3 summarize.py "results/$c-#0.sca" --horizon-seconds 45
       done
   done

Can the sensor recover after pickup?
------------------------------------

In ``withdrawal.ini``, the ship collects the reading at 5 s. A direct
sensor-to-shore link opens at 35 s. This gives the sensor a second
way to reach shore if the ship loses its planned contact at 25 s.
All three links use wired PPP. The scenario changes the agents'
knowledge of contact availability while the physical links stay up.

.. figure:: figures/withdrawal.svg
   :width: 100%
   :alt: With both nodes informed, source recovery restores delivery at 35.001752 seconds. With only the sensor informed, the later copy is a duplicate.

   In all three runs the sensor submits the same bundle at 5 s.
   The notice at 12 s reaches the nodes shown in the second column.
   Compare the two shore arrivals in the last row with the single
   delivery to the application.

From ``showcases/dtncollection``, run the comparison or open one case
in Qtenv.

.. code-block:: sh

   python3 check_withdrawal.py --mode release
   ardora --release -u Qtenv -f withdrawal.ini -c WithdrawalRecovery -r 0

Start with ``WithdrawalDisabled``. Both nodes hear the news at 12 s.
The relay cancels its send and the sensor has already used its one
attempt. In ``WithdrawalRecovery``, enable
``recoverWithdrawnRoute`` at the sensor. The direct link carries the
retained copy at 35 s. Shore receives it at 35.001752 s.

Now try ``WithdrawalFalseAlarm``. The relay receives no notice and
sends at 25 s. The sensor still sends at 35 s. The receiver's UDP
adapter counts two arrivals. The bundle agent remembers the first
identity and delivers the reading once. Finally, ``WithdrawalExpiry``
shortens the lifetime to 30 s. The original bundle expires at
31.001 s and cannot use the direct link.

Next, follow :doc:`two observations sharing a contact <../../scheduledobservation/doc/index>`.

The README explains the per-hop accounting:
:download:`README <../README.md>`.
