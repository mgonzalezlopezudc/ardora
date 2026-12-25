How ships reserve radio time
============================

A radio channel is quiet. Two ships have messages ready and a
third has announced that it will transmit shortly. Which time
slots can the first two ships safely choose?

In the Automatic Identification System (AIS) each ship builds a
local schedule from the broadcasts it decodes. A ship that missed
the announcement sees a different set of opportunities. Follow a
binary broadcast (Message 8) through three access methods in ARDORA
and measure the wait from request to transmission.

.. figure:: access.svg
   :width: 100%
   :alt: Three slot maps show a free candidate, a repeating shore reservation and an announced future transmission.

   Each square represents one slot on a single channel, with gaps compressing
   elapsed time. Read the three rows independently: only the bottom row
   (ITDMA) requires an earlier position report to announce the upcoming data
   transmission.

.. video:: access-packets.mp4
   :width: 100%
   :align: center

``BinaryBroadcastRatdma``, run 0. The ship submits its binary broadcast at
132 s and starts transmitting 160 ms later. Compare its airtime with the
adjacent position reports.

Read a minute as a schedule
---------------------------

AIS divides each UTC minute on a single VHF channel into 2,250
equal time slots, yielding a slot duration of

.. math::

   T_{\text{slot}} = \frac{60\;\text{s}}{2{,}250} \approx 26.667\;\text{ms}.

In routine operation, vessels maintain periodic position reports using
Self-Organized TDMA (SOTDMA), where each transmission reserves its own
repeating future slot. For an unscheduled burst a station can choose an
available slot by Random Access TDMA (RATDMA). A shore station can reserve
repeating blocks by Fixed Access TDMA (FATDMA). With Incremental TDMA (ITDMA),
a station announces a future slot in an earlier transmission.

Whenever a receiver decodes an announcement, it marks the corresponding future
slots busy in its local frame map. Because range limits or interference can
cause a station to miss an announcement, two ships can hold slightly different
views of the same channel—so a reservation is valuable coordination
information, never an absolute guarantee of collision-free reception.

**Random access (RATDMA).** A Class A vessel submits a binary broadcast at
132 s and searches its local slot map for a free contiguous run of slots. In
this run, the first transmission begins 160 ms later—exactly six slot
intervals after submission—so the observed latency captures the wait for an
open access opportunity rather than transmission time alone.

**Fixed access (FATDMA).** A shore base station broadcasts Message 20 to
reserve a repeating block of slots on its channel. Here, the configured block
starts at slot 12, spans five consecutive slots, and repeats every 25 slots,
setting aside 5/25 = 20% of the advertised channel while active.
Nearby vessels learn of this reservation from Message 20 and avoid those slots
even if the base station leaves a particular occurrence silent.

.. literalinclude:: ../../../../examples/ais/omnetpp.ini
   :language: ini
   :lines: 84-86

**Incremental access (ITDMA).** A Class B self-organizing (SO) vessel embeds
a slot offset inside a regular position report (Message 18) to pre-announce a
later transmission. In the supplied run, the advertised increment is 28 slots,
predicting a separation of

.. math::

   \Delta t = 28 \times \frac{60\;\text{s}}{2{,}250} \approx 746.667\;\text{ms}.

Adding this interval to the carrier report at 4627.066667 s places the
announced binary broadcast at 4627.813333 s.

In :ned:`AisHarbor`, :ned:`AisBinaryBroadcastApp` supplies the data and the
request time. :ned:`AisMac` checks its own slot map and asks
:ned:`AisRadioPort` to transmit. Measure from the request to the **first**
transmitted bit. The time from that bit to the end of the burst tells you how
long the channel was occupied, a different cost.

Test the prediction
-------------------

From ``examples/ais`` with release builds of INET and ARDORA, run all three
configurations with seed set 1. The custom log prefix tags every line with
simulation time and the owning module path so you can trace each request
across stations.

.. code-block:: sh

   for c in BinaryBroadcastRatdma BinaryBroadcastFatdma BinaryBroadcastItdma; do
       ardora --release -u Cmdenv -c "$c" -r 0 --cmdenv-express-mode=false \
           '--cmdenv-log-prefix=[%t|%m] ' --cmdenv-log-level=warn \
           '--**.app.cmdenv-log-level=info' > "$c.log"
       grep 'Message 8' "$c.log"
   done

Find ``Submitted``, ``result 0`` and ``Received`` in that order. In the FATDMA
case the MAC gives the frame to the radio at 121.653333 s. That is when the
sender logs ``result 0``. The vessel decodes the broadcast around 121.749171
s. Measuring only between handoff and reception would hide the initial access
wait starting at 121 s.

Change a single choice
----------------------

Rerun the incremental-access case with
``'--*.ship[0].mac.preferReservedBroadcastAccess=false'``, keeping the same
seed and submission time. Because the request arrives just before the original
carrier report, even a minor policy change alters the access path and lets the
station take an earlier random-access opportunity instead of waiting for the
ITDMA announcement. Looking only at the decoded Message 8 payload at the
receiver, could you tell which access mechanism carried it?

Continue with :doc:`../../multislot/doc/index` to see how multi-slot framing
turns fragmented free slots into an overestimate of usable channel capacity.
