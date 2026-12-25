An announced JANUS repeat
=========================

The first JANUS report reaches the buoy at 3.4 s. How soon
should the buoy listen for another? A periodic source and a
sender announcing a repeat can produce identical first arrival
times while giving the receiver different information.

In ``PointToPoint`` a five-second period belongs to the source
configuration. The buoy cannot read it from the packet. In
``SingleRepeat`` the receiver can decode a repeat interval.
Apply it to the start of the first frame.

Cover the bottom row in the figure. The sensor starts at 2.2 s.
The sound takes 0.1 s to travel 150 m. A repeat is due nine seconds
after the first transmission starts. When will the buoy hear its
first bit? When can the application read the message?

A JANUS announcement is itself an acoustic packet. :ned:`JanusApplication`
prepares the announcement and the follow-up. :ned:`JanusMac` still has to
listen before each transmission. Compare the **announced** start with the
actual radio start, then check when the buoy delivers the second frame. Only
the last event confirms that the repeat arrived intact.

.. figure:: figures/repeat.svg
   :width: 100%
   :alt: The second regular departure is at 7.2 seconds. The repeat follows sensing from 9 to 11.2 seconds and arrives at the buoy from 11.3 to 12.4 seconds.

   Comparison of ``PointToPoint`` and ``SingleRepeat``. Blue spans show the
   first two transmissions in each run, while teal spans show reception of the
   announcement and repeat in ``SingleRepeat``. The thin line connecting them
   represents the buoy's advance knowledge of the scheduled slot; the channel
   remains free of these two packets during the intervening gap.

.. video:: scheduling-packets.mp4
   :width: 100%
   :align: center

``SingleRepeat``, run 0. The announcement leaves at 2.2 s and the follow-up
at 11.2 s. The interval runs from one departure to the next.

Work backward from the promised time
-------------------------------------

The announcement uses repeat index 2 from ANEP-87 Edition A Version 2,
Annex C. It means **nine seconds from the start**. Draw three marks
on the sender's clock.

* **2.2 s.** The announcement leaves after an initial listen. Both
  packets entered the queue at 0 s. Measuring from that event would
  put the repeat 2.2 s too early.
* **11.2 s.** Add nine seconds to the actual departure. This is the
  opportunity to transmit the follow-up.
* **9.0 s.** Count back 22 observation windows of 100 ms each from
  11.2 s. This is when the sender must start listening again.

At the buoy, the first packet starts to arrive at 2.3 s. Adding the
same nine seconds puts the next leading edge at **11.3 s**. The frame
lasts 1.1 s, so the buoy expects to finish at **12.4 s**. It can make
this prediction using its own reception times. If the sensor moves
away between transmissions, the later flight takes longer. Try the
:doc:`moving sensor <mobility>` to see the size of that error.

How the buoy learns the schedule
---------------------------------

Look inside the :doc:`64-bit baseline </doc/src/users-guide/ch-janus>`.
With the schedule flag set, the first eight of the 34 application
bits carry a selector and a seven-bit index. The selector chooses
the repeat table and the index selects the interval. That leaves
26 bits for the observation. The follow-up clears the schedule flag,
so there is no promise of a third transmission.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 48-52

The application prepares the pair. The medium access control (MAC)
layer schedules it once the radio actually starts the announcement.
This distinction matters whenever contention delays that first start.

How much of the gap is reserved?
--------------------------------

Only the expected reception interval, from 11.3 s up to 12.4 s,
is marked occupied by the repeat. Between the end of the announcement
at 3.4 s and this interval there are **7.9 s** with no claim from
the pair. A different transmitter would still need to satisfy its own
access rules.

The sender can lose the opportunity if the channel is busy or
the matching follow-up is missing. In either case the buoy still
has the schedule it decoded. To distinguish an unfulfilled promise
from an actual transmission, check the radio starts and the packets
delivered to the application.

Check the prediction
---------------------

Run both configurations in ``showcases/janus``. Compare the first two
departures and deliveries before counting all 30 seconds.

.. list-table::
   :header-rows: 1

   * - Configuration
     - First two departures
     - First two deliveries at the buoy
   * - PointToPoint
     - 2.2 s and 7.2 s
     - 3.4 s and 8.4 s
   * - SingleRepeat
     - 2.2 s and 11.2 s
     - 3.4 s and 12.4 s

The periodic source generates reports every 5 s and the buoy receives
six. The announced pair delivers two. The two applications offer
different workloads, so the totals alone cannot measure efficiency.

.. code-block:: sh

   results=$(mktemp -d)
   for config in PointToPoint SingleRepeat; do
       ardora --release -u Cmdenv -c "$config" -r 0 --result-dir="$results" \
           --cmdenv-express-mode=false > "$results/$config.log" || exit 1
   done
   grep -F 'node[1].app baselineReceived:count' "$results"/*.sca
   grep -F 'on JANUS baseline' "$results/SingleRepeat.log"

Read the receiver's log
------------------------

In Qtenv, run ``SingleRepeat`` to 12.5 s. Inspect the first
``JANUS baseline`` packet and compare its schedule flag with the
follow-up. In the terminal log, look for these four events.

.. code-block:: text

   Time (s)    Module         Event
    2.2        node[0].radio  Announcement starts
    3.4        node[1].app    Announcement delivered
   11.2        node[0].radio  Follow-up starts
   12.4        node[1].app    Follow-up delivered

Why can the buoy receive two packets with ``energyBusy:sum = 0``?
The MAC samples power when it has traffic to send. The buoy has
none during this run. Its ``energyBusy`` and ``accessBusy`` vectors
have no samples. At the sender, the two listening intervals give
44 samples of each signal, all clear. To inspect an actual busy
window, open :doc:`contention` and follow node 1.
