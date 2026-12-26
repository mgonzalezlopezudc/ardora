What does a terrestrial VDE confirmation prove?
===============================================

The vessel has a successful radio confirmation for a temperature
reading. Can the shore application still be missing it?

An acoustic UDP datagram brings the reading to the vessel. An
acknowledged terrestrial VHF Data Exchange (VDE-TER) request
carries it to a coast station. From there, the radio reply and the
UDP packet heading for shore take separate paths. Trace both in
ARDORA before changing the port on the last hop.

.. figure:: figures/vde-path.svg
   :align: center
   :width: 100%
   :alt: Message 92 travels to the base station and Message 13 returns to the ship.

   The vessel receives its VDE-TER acknowledgment over VHF radio while the base
   station forwards the observation to the shore sink over an independent UDP
   link.

.. figure:: media/qtenv-vdegateway.png
   :align: center
   :width: 88%
   :alt: Qtenv canvas of AcousticToVdeTer showing the seabed sensor, surface buoy, and VDE vessel in the blue offshore ocean communicating with the coastal base station, shore bridge, and shore sink on the light-gray shore.

   ``VdeTer`` opened in Qtenv, showing the seabed acoustic sensor, surface buoy,
   and vessel offshore alongside the coastal VDE base station, bridge, and
   shore sink.

To see how separating radio completion from final shore receipt can reorder
arrivals across multiple bearers, compare
:doc:`terrestrial, wired and satellite paths <../adaptive/doc/index>`.

.. video:: maritimegatewayvde-packets.mp4
   :width: 100%
   :align: center

``VdeTer``, run 0. Follow address resolution, the acoustic report, the
VDE-TER transfer and the shore bridge. Notice when the radio acknowledgment
returns.

Who can confirm delivery?
-------------------------

When the coastal base station receives the vessel’s VDE-TER short data
message, it can forward the reading and acknowledge the transfer. The
vessel learns of success only when the acknowledgment returns.

Follow the two messages that leave the base station. The acknowledgment
returns by radio to the vessel, where :ned:`MarineVdeTerGateway` learns the
outcome of its request. At the same station :ned:`MarineVdeTerReceiver` passes
the reading towards :ned:`MarineVdeUdpEgress`. That bridge sends a new UDP
datagram to :ned:`MarineObservationSink`.

A delayed acknowledgment keeps the vessel waiting while the reading can
already be at shore. Conversely, if the bridge sends to a port with no
listener, the vessel can record a success even though the application gets
nothing.

Give the outbound UDP leg 10 ms of delay and let the radio acknowledgment
wait 1 s for channel access. Which endpoint learns of the observation first?
Reverse the delays and try again. To check the order, match each radio
request to its completion and each observation to its first receipt at
shore. The ship’s success count alone cannot tell you which event came
first.

Connecting the underwater and VHF networks
------------------------------------------

The seabed sensor and shore sink sit on disjoint IPv4 subnets, bridged in the
middle by a VDE-TER link addressed via Maritime Mobile Service Identities
(station IDs) rather than IP addresses. No single UDP socket spans all three
segments. The inherited configuration below marks each ownership handoff:

.. literalinclude:: ../../../examples/maritimegatewayvde/omnetpp.ini
   :language: ini
   :lines: 54-68

At 1 s, source 42 generates a temperature observation addressed to the buoy at
10.1.0.2 on port 2000. The ingress module decodes the record and passes it
locally to ``ship.terApp``, which addresses coast station 244000001. At shore,
the receiver expects ship identifier 244001001 and hands the accepted record to
``shoreBridge``, which originates a new UDP datagram from 10.2.0.1 to 10.2.0.2
on port 3000.

Expand the buoy and ship in Qtenv. The connection from ingress to the TER
application stays inside the station, so there is no fourth radio hop. At
the coast, follow the observation from the VHF receiver to ``shoreBridge``.

Following a short data request
------------------------------

The vessel sends Message 92 on a random access channel (RAC). The request is
still pending when the coast station replies with Message 13 on the channel
labelled ``ASC`` in the trace. The observation’s 30 s age limit runs from
the moment the seabed sensor took the sample. Waiting for acoustic and VHF
access uses up part of that time.

Count the ship’s requests and successful completions, the base station’s
handoffs and the distinct records received at shore. In this single-packet
run, all four counts are 1. Use the timestamps to put the last three events
in order.

As a diagnostic exercise, predict which columns change when the post-bridge UDP
link drops the packet versus when the VHF acknowledgment is lost. The first
failure shows up immediately as a gap between base handoffs and shore receipts;
the second requires inspecting the ship's pending request state and return
feedback.

Running the showcase
--------------------

Run from
``showcases/maritimegatewayvde``:

.. code-block:: sh

   ardora --debug -u Cmdenv -c VdeTer -r 0..4

Open :download:`VdeTer.anf <../VdeTer.anf>` in the OMNeT++ IDE to inspect the
gateway and shore sink counters side by side.

Results
-------

Each 24 s run gives one ship request, one successful completion and one
distinct reading at shore. Check the handoff at the base station and the
receipt of the UDP packet separately. Neither counter comes from the radio
confirmation.

Inspecting VDE-TER and AIS packets in Qtenv
-------------------------------------------

Run ``VdeTer`` in Qtenv to watch the ship's VHF radio transmissions arriving at
the coastal base station in Qtenv's bottom packet log:

.. figure:: media/qtenv-vdegateway-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of VdeTer showing repeated AIS VHF burst messages from ship to baseStation alongside the offshore ocean and coastal shore topology.

   Live Qtenv view of ``VdeTer``. The packet log captures repeated
   ``AIS VHF burst`` transmissions (protocol ``AIS VHF frame Message``) from
   ``ship`` to ``baseStation`` alongside the acoustic-to-VDE-TER observation
   flow; inspect any row to compare its VHF link framing against the bridged
   shore UDP datagram.

When two successful requests carry one object
---------------------------------------------

Real observations often exceed the payload of a single short data message. The
bulk configuration segments a 320-byte object into two records transmitted 4 s
apart, both tagged with the same object identity and original generation
timestamp. At shore, the sink must reassemble the bytes, verify the object's
cyclic redundancy check (CRC), and enforce an end-to-end age limit. Counting
individual radio segments as completed observations would artificially double
application throughput.

Run all three bulk cases from this directory. ``BulkTer`` allows 45 s at
shore. ``BulkTerShoreExpiry`` cuts that to 12 s. ``BulkTerUnboundShorePort``
sends the bridged datagrams to port 3001 while the application listens on port
3000.

.. code-block:: sh

   for c in BulkTer BulkTerShoreExpiry BulkTerUnboundShorePort; do
       ardora --release -u Cmdenv -f bulk-observatory.ini -c "$c" -r 0 || exit 1
   done

.. list-table:: Seed-zero counts over 55 seconds
   :header-rows: 1

   * - Case
     - TER successes
     - Base handoffs
     - Objects complete
     - Objects expired
   * - Original
     - 2
     - 2
     - 1
     - 0
   * - Short age limit
     - 2
     - 2
     - 0
     - 1
   * - Unbound port
     - 2
     - 2
     - 0
     - 0

Looking solely at completed objects, the last two rows appear identical.
Check ``expiredObjects`` on ``shore.app[0]``. With a short age limit, the
application receives some segments and starts to reassemble the object. Time
runs out before it finishes. With an unbound port, no segment reaches the
application, so there is nothing to expire. Together, these controls
localize failures cleanly to opposite sides of the receiving socket.

For a scenario where every observation arrives intact yet some miss their
operational deadline, compare :doc:`../../maritimegateway/freshness/doc/index`.

The README defines all gateway and shore counters:
:download:`README <../README.md>`.
