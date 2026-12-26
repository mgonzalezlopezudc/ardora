Can a common clock prevent an underwater collision?
===================================================

Two sensors have packets ready to send. Give them perfectly synchronized
clocks and tell them to wait for the next slot. You may have just arranged
a longer collision than they would have managed on their own.

A clock tells a sender when a slot starts. An assignment tells
it whose turn it is. Compare immediate access, carrier sensing,
slotted ALOHA and assigned time slots in ARDORA. Then move just
one source's reporting time by half a second.

In :ned:`SharedChannel` the two applications together generate the same four
reports in each run. :ned:`AcousticSlottedAlohaInterface` lets either sender
use the next slot. :ned:`AcousticTdmaInterface` gives each sender its own
slot. Line up the arrival intervals at the buoy, then count deliveries.
Compare the reported mean delays only after checking how many reports survived
to contribute to each mean.

.. figure:: scheduling.svg
   :width: 100%
   :alt: Slotted ALOHA starts both first reports at 2 s. TDMA separates them into starts at 2 and 4 s.

   Read down the solid line at 2 s. In the top schedule both sensors
   can start. In the bottom one, B must wait. Dots mark when the
   reading is ready, thin lines show the wait and thick bars show
   the time spent sending. Add 100 ms to reach the buoy.

.. video:: scheduling-packets.mp4
   :width: 100%
   :align: center

Watch the assigned slots in run 0. B has data ready at 1.6 s. Keep an
eye on B while the channel sits idle between the end of A's transmission
and the start of B's turn.

Put the first four reports on a clock
--------------------------------------

Place the buoy halfway between sensors A and B, 150 m from each.
Sound travels at 1,500 m/s here. The buoy hears either sender after
100 ms. The *other sensor* hears it after 200 ms. Try moving the
:doc:`buoy </doc/src/users-guide/sharing>` to see why those two
delays answer different questions.

A prepares reports at 1 and 6 s. In run 0, B prepares its reports at
1.6 and 6.6 s. Each contains 49 bytes of data. UDP and IPv4 add
28 bytes and the physical header adds 12. Count the medium access
control (MAC) fields too. At 1,000 bit/s with a 100 ms preamble,

* **Immediate, Slots and Assigned** add 23 MAC bytes. The total is
  112 bytes and the burst lasts :math:`0.100 + 8(112)/1000 = 0.996` s.
* **Sense** adds a 17-byte header and a 4-byte frame check sequence.
  The total falls to 110 bytes and the burst lasts 0.980 s.

Predict what the buoy will hear
-------------------------------

**Send immediately (ALOHA).** Add 100 ms to each departure. The buoy
hears A from 1.100 to 2.096 s and B from 1.700 to 2.696 s. The last
396 ms of A overlap the first 396 ms of B. The receiver loses both.
Five seconds later the same thing happens again.

**Listen first (carrier sense multiple access, CSMA).** Check the
actual transmission times. A's first burst starts at 1.300 s after
the access procedure. B begins hearing A at 1.500 s, just 100 ms
before B has a report ready. It hears the end at 2.480 s and starts
then. The buoy hears A from 1.400 to 2.380 s and B from 2.580 to
3.560 s. Both survive. If B had listened at 1.400 s it would have
heard silence while A's wave was still on its way.

**Wait for a boundary (Slotted ALOHA).** Both senders take the first
eligible 2 s boundary, starting at 2 s. Here the probability of
taking an eligible slot is one. The entire first pair overlaps.
Why does the second pair survive? A is ready *on* the 6 s boundary
and uses it. B misses that boundary and sends at 8 s.

**Wait for your turn (time division multiple access, TDMA).** A owns
the slots at 2 and 6 s. B owns those at 4 and 8 s. Each slot reserves
0.5 s of guard time, leaving 1.5 s for the 0.996 s burst. All four
reports arrive. B pays for that assurance on its first report. It
waits 2.4 s, transmits for 0.996 s and adds another 0.100 s of travel
time. The reading is already **3.496 s old** when it arrives.

.. literalinclude:: ../../../acousticnetwork/schedule.ini
   :language: ini
   :lines: 22-31

Move B half a second later
---------------------------

Run 1 changes B's generation times to 2.1 and 7.1 s. Before running it,
find the gap between the first two arrivals under immediate access.
Which slots will B use under each clocked scheme?

From ``showcases/acousticnetwork``, run the two phases for each
scheme. The included example normally sends raw bytes. That conversion
discards the simulation tag carrying the creation time. Keep the tag for
this measurement so the sink can record end-to-end delay. An empty
delay histogram alone cannot tell you whether packets arrived.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in Immediate Sense Slots Assigned; do
       ardora --release -u Cmdenv -f schedule.ini -c "$c" -r 0,1 \
           '--**.wlan[*].radio.sendRawBytes=false' --result-dir="$runs" || exit 1
   done
   awk '$1=="scalar" && $2=="SharedChannel.sink.app[0]" && $3=="packetReceived:count" {
            print FILENAME, $4, "received"
        }
        $1=="statistic" {
            delay=($2=="SharedChannel.sink.app[0]" && $3=="endToEndDelay:histogram")
        }
        delay && $1=="field" && $2=="mean" {print "Mean delay", $3, "s"}' "$runs"/*.sca

.. list-table:: Reports received out of four and mean delay of those received
   :header-rows: 1

   * - Scheme
     - B ready at 1.6 s
     - B ready at 2.1 s
   * - Immediate
     - 0, undefined
     - 4, 1.096 s
   * - Sense
     - 4, 1.745 s
     - 4, 1.345 s
   * - Slots
     - 2, 1.796 s
     - 4, 2.046 s
   * - Assigned
     - 4, 2.296 s
     - 4, 2.046 s

In run 1 the immediate arrivals have 104 ms to spare. Both clocked
schemes put B in the 4 and 8 s slots. All four schemes now deliver
every report, but the clocked ones add 950 ms to the mean delay
compared with sending immediately.

Return to run 0. Would you prefer a mean of 1.796 or 2.296 s?
The smaller mean excludes the first report from *each* sensor.
If a reading has a deadline, count how many of the four reach the
buoy in time. These two phases illustrate a mechanism. To estimate
performance across many start times, try the
:doc:`periodic traffic experiment <../../../acousticnetwork/doc/index>`.
For senders that negotiate a turn on demand, continue with
:doc:`../../../acousticfama/doc/index`.
