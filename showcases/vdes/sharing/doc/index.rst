Why a terrestrial grant can delay a satellite reply
===================================================

Ship 1 receives a message from a satellite. It can acknowledge
the message eight seconds later, but stays silent. The reason is a radio
message addressed to **ship 0**. Why should ship 1 obey it?

A coast station can reserve part of a radio channel for a ship's
upload. It broadcasts this permission, called a *grant*, so that
other ships know when to keep clear. Ship 1 hears the grant before
its turn to use the same channel for a satellite reply.

In the VHF Data Exchange System (VDES), the terrestrial service
(VDE-TER) and satellite service (VDE-SAT) can share a pair of
channels under ITU-R M.2092. Ships send on one and listen on the
other. In this example the satellite reply and the upload to shore
both need the channel that ships use to send.

Follow two events in ARDORA. First, find when ship 1 receives the
1,800 bytes. Then check when the satellite learns of that delivery.
Compare the same exchange with and without the reservation.

.. figure:: exchange.svg
   :width: 100%
   :alt: Shore to Ship 0, Terrestrial grant. Ship 0 to Shore, 300-byte upload. Satellite to Ship 1, 1,800-byte downlink. Ship 1 to Satellite, Acknowledgment.

   Two exchanges share an uplink resource. Ship 1 hears the terrestrial grant
   for ship 0 and defers its own reply to the satellite.

.. video:: sharing-packets.mp4
   :width: 100%
   :align: center

``SharedChannelsWithAllocation``, run 1. The terrestrial allocation blocks
the reply at 136.133 s. Ship 1 waits for the next satellite grant and
replies at 155.333 s.

Follow **ship 1**, even when the grant names ship 0. Ship 1’s :ned:`VdeTerMac`
hears the allocation. Its :ned:`VdeSatMac` has data to acknowledge on the
shared uplink. Match the time, channel and direction of the grant to the
proposed reply. Check when the satellite hears the acknowledgment as well as
when ship 1 received the data.

Read a grant in three dimensions
--------------------------------

Compare the time, the frequency band and the direction of the two
transmissions. A ship sends on the *uplink* and receives on the
*downlink*. A terrestrial upload and a satellite reply both use the
uplink. They can still occur at the same time if they use separate
frequency bands.

On pair C the reply would use the same band as the upload. The first
chance to reply comes at 136.133 s, just 136.8 − 136.133 = 0.667 s
before the reservation ends. Ship 1 knows about the grant, so it
stays silent.

Ship 1's application already has the data at 127.992 s. Only the
satellite has to wait to learn of that success. Compare the time
when the ship receives the last byte with the time when the
satellite receives confirmation.

.. figure:: reply-opportunity.svg
   :width: 100%
   :alt: Ship 1 receives data at 127.992 s but its reply at 136.133 s would fall inside the terrestrial grant. It replies at 155.333 s.

   Read the clock at ship 1 in ``SharedChannelsWithAllocation``, run 1. The grant
   for ship 0 occupies lane 5 from 129.6 to 136.8 s. The next satellite
   opportunity comes well after that grant ends.

Separating channel sharing from a larger data block
---------------------------------------------------

A coast station schedules terrestrial uploads. A satellite schedules
replies to its own transmissions. The ship must consult both schedules.
Keep the traffic and satellite track fixed between runs 0 and 1
of ``SharedChannels``. Compare their block sizes first. Then change
ship 0's upload to see the effect of the grant.

1. ``SharedChannels`` run 0 (sharing disabled) sends the 1,800-byte downlink
   over dedicated **pair A** using **Link ID 25** (50 kHz, 597 information bytes per
   90-slot burst), requiring 4 fragments.
2. ``SharedChannels`` run 1 (sharing enabled) moves the data and acknowledgment
   to **pair C** using **Link ID 28** (100 kHz, 2,640 information bytes per
   90-slot burst). Pages and grants stay on pair A. Because Link ID 28
   carries a much larger information block, the entire 1,800-byte segment fits
   into a single fragment.
3. ``SharedChannelsWithAllocation`` run 1 keeps pair C and Link ID 28 fixed and
   replaces ship 0's short request with a 300-byte upload. The coast station
   broadcasts a grant reserving lane 5 from 129.6 to 136.8 s. Compare ship 1's
   reply with the reply in the preceding run.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 125-131

Read the addresses before interpreting the conflict
---------------------------------------------------

Ship 0 requests the terrestrial upload. Ship 1 receives the satellite
downlink. Looking only at ship 1's transmit queue would miss the conflict.
Look for the grant that ship 1 overheard when the coast station answered
ship 0.

The satellite submits the segment at 100 s. On pair C, ship 1
receives it at 127.992 s, a delay of 27.992 s. Without the
overlapping grant, confirmation reaches the satellite at 136.261 s.
That adds 8.269 s after delivery.

With the grant, ship 1 skips the opportunity at 136.133 s and
replies at 155.333 s. Subtract the two times to predict how much
longer the satellite waits for confirmation. Look for an extra
**19.200 s** in the bars below.

**Could interference explain the missing reply?** If ship 1 had transmitted at
136.133 s, the radio trace would show a transmission starting at the ship. A
collision that destroyed the burst would then show up as a failed reception at
the satellite. The timeline below shows no such transmission at
136.133 s. Ship 1 deferred its reply. The satellite waits longer for
confirmation, and the application receives the data just once.

Run the showcase
----------------

From ``showcases/vdes``, run both channel pairs in each configuration. See
:ref:`vdes-showcase-figures` to capture the debug traces used for the plots:

.. code-block:: sh

   for config in SharedChannels SharedChannelsWithAllocation; do
       for run in 0 1; do
           ardora --debug -u Cmdenv -c "$config" -r "$run"
       done
   done

.. figure:: qtenv.webp
   :alt: Qtenv shows the shore station, satellite, and three vessels in the overlapping-grant run.

   The ``SharedChannelsWithAllocation`` run 1 setup in Qtenv.

Results
-------

.. list-table::
   :header-rows: 1

   * - Satellite data path
     - Data fragments
     - First acknowledgment RF (s)
     - Sender confirms (s)
   * - Pair A, Link ID 25
     - 4
     - 136.133
     - 196.261
   * - Pair C, Link ID 28
     - 1
     - 136.133
     - 136.261
   * - Pair C, Link ID 28 with overlapping terrestrial grant
     - 1
     - 155.333
     - 155.461

Although all three runs carry the same 1,800-byte segment, Link ID 28's larger
information block reduces the transfer from four fragments to one. Across both
pair-C runs, ship 1 receives the payload at the exact same instant (127.992 s);
the 19.2 s shift in sender confirmation comes solely from deferring the
conflicting uplink acknowledgment.

.. figure:: downlink-latency.png
   :alt: Pair A confirms in 96.261 seconds. Pair C confirms in 36.261 seconds without a terrestrial grant and in 55.461 seconds with the grant.

   Time from downlink submission to complete delivery at ship 1 and
   confirmation at the satellite. The overlapping grant adds 19.2 s to
   confirmation with pair C.

.. figure:: shared-acknowledgment.png
   :alt: Two pair-C timelines showing the terrestrial grant and later satellite acknowledgment.

   Selected RF starts from the debug traces, with the first shared
   acknowledgment opportunity marked in both runs.
