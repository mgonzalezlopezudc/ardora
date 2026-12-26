What does a terrestrial VDE confirmation prove?
===============================================

The vessel gets two successful radio confirmations. The shore application
completes one object. Run the transfer again with a shorter lifetime and
the vessel gets the same two confirmations. This time the application
completes nothing.

**Trace the two paths out of the coast station.** Start with a single
temperature reading. It reaches the vessel in an acoustic UDP datagram and
crosses to the coast by terrestrial VHF Data Exchange (VDE-TER). The
station acknowledges the vessel over radio and sends a new UDP datagram
towards shore. Which of those paths can tell you whether anyone was
listening on the destination port?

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

To see a later reading beat an earlier one to shore, compare
:doc:`terrestrial, wired and satellite paths <../adaptive/doc/index>`.

.. video:: maritimegatewayvde-packets.mp4
   :width: 100%
   :align: center

``VdeTer``, run 0. Follow address resolution, the acoustic report, the
VDE-TER transfer and the shore bridge. Notice when the radio acknowledgment
returns.

Who can confirm delivery?
-------------------------

Pause when the coast station decodes the short message. From here on you
need two log entries.

On board, :ned:`MarineVdeTerGateway` gets the result when the radio
acknowledgment arrives. At the coast station, :ned:`MarineVdeTerReceiver`
hands the reading to :ned:`MarineVdeUdpEgress`. That bridge sends a new UDP
datagram to :ned:`MarineObservationSink`.

The reading can reach shore while the ship is still waiting for the reply.
Send the datagram to an unused port and the reply can come back even though
the application saw nothing.

On paper, give the outgoing UDP datagram a 10 ms trip. Make the radio
acknowledgment wait 1 s for channel access. Reverse the delays. In both
cases the ship sees one success. To tell which event came first in the
trace, match the request to its completion and the observation to its first
receipt at shore.

Connecting the underwater and VHF networks
------------------------------------------

Follow the addresses in the inherited configuration. The sensor and sink
use separate IPv4 subnets. Between them, the VDE-TER stations address each
other by Maritime Mobile Service Identity (MMSI). You’ll need a different
UDP socket on each side of the radio link.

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

Run ``VdeTer`` in Qtenv. In the packet log at the bottom of the window,
find a VHF transmission from the ship that reached the coastal base
station.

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

Send a 320-byte object. The bulk configuration splits it into two records
and sends them 4 s apart. Look at the object identifier and generation time
on the second record. Both still belong to the first transmission.

At shore, wait for the sink to reassemble the bytes, verify the cyclic
redundancy check (CRC) and enforce the age limit. If you count the two
successful radio requests as two delivered objects, you’ve just doubled
your throughput on paper.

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

**Start with the expiry counter.** Check ``expiredObjects`` on
``shore.app[0]``. With the shorter age limit the application started
reassembly and ran out of time. Trace the object’s age back to its first
emission. In the unbound-port run no segment reached the application, so
nothing could expire. Compare the bridge’s destination port with the port
the application opened.

For a scenario where every observation arrives intact yet some miss their
operational deadline, compare :doc:`../../maritimegateway/freshness/doc/index`.

Use the counter definitions in the :download:`README <../README.md>` to
match each handoff to the module that recorded it.
