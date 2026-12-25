When one AIS slot is too small
==============================

A shore station needs to broadcast 100 bytes. Four free slots
appear in its schedule, with one occupied slot between each pair.
Can the station use those gaps?

An AIS binary broadcast (Message 8) occupies one continuous burst.
Calculate a lower bound from the payload bits, then add the
framing cost. In ARDORA, follow the application request to the
radio and compare its reservation with the actual burst length
and the time of reception aboard the ship.

In :ned:`AisHarbor`, :ned:`AisBinaryBroadcastApp` supplies one message.
:ned:`AisMac` must find neighbouring slots on one channel before
:ned:`AisRadioPort` can send the burst. At the receiving ship look for one
decoded message. A four-slot reservation still carries just one copy.

.. figure:: multislot.svg
   :width: 100%
   :alt: A 40-byte message spans two slots and a 100-byte message spans four. Four isolated slots cannot carry the longer burst.

   Colored spans indicate occupied slot intervals, although the physical radio
   burst can finish before the final slot boundary. The bottom row illustrates
   a fragmented schedule where half the channel is free yet no multi-slot burst
   can fit.

.. video:: multislot-packets.mp4
   :width: 100%
   :align: center

``BinaryBroadcastFatdma``, run 0. One 100-byte payload occupies four
consecutive slots. The radio sends a single burst lasting about 96 ms.

A bit budget with overhead
--------------------------

AIS transmits over VHF using GMSK at 9,600 bit/s. Across a
single 26.667 ms slot, that rate yields exactly

.. math::

   N_{\text{slot}} = 9{,}600\;\text{bit/s} \times \frac{60\;\text{s}}{2{,}250} = 256\;\text{bit periods}.

Before adding the sender’s Maritime Mobile Service Identity (MMSI), application identifiers, HDLC flags, CRC, training
sequence, or guard time, a 40-byte payload already requires 320 bits and a
100-byte payload requires 800 bits. Dividing by 256 and rounding up gives a
lower bound of

.. math::

   \left\lceil \frac{320}{256} \right\rceil = 2\;\text{slots} \qquad \text{and} \qquad
   \left\lceil \frac{800}{256} \right\rceil = 4\;\text{slots},

respectively. Both measured bursts fit the lower bounds in this example. The
exact bit pattern also matters. HDLC inserts a zero after five consecutive
ones. This *bit stuffing* can push a message close to a slot boundary into the
next slot.

Crucially, a multi-slot Message 8 is transmitted as one continuous radio burst
and decoded as a single unit—unlike four separate single-slot messages that
could each succeed or fail independently. In the alternating schedule at the
bottom of the figure, 50% of the slots are idle, yet the longest contiguous
run is a single slot, leaving zero capacity for either a two-slot or four-slot
broadcast.

Begin with a short message
--------------------------

Run the four broadcast configurations from ``examples/ais`` with their default
seed set and simulation time limits. Note that ``BinaryBroadcastItdma`` runs
to 4,632 simulated seconds so that the binary submission lands right next to a
scheduled Class B position report.

.. code-block:: sh

   for c in BinaryBroadcast BinaryBroadcastRatdma BinaryBroadcastFatdma BinaryBroadcastItdma; do
       ardora --release -u Cmdenv -c "$c" -r 0 --cmdenv-express-mode=false \
           '--cmdenv-log-prefix=[%t|%m] ' --cmdenv-log-level=warn \
           '--**.app.cmdenv-log-level=info' > "$c.log"
       grep 'Message 8' "$c.log"
   done

In ``BinaryBroadcast.log``, locate the three submissions at 132, 137, and
146 s originating from two vessels and the shore base station. Because
multiple listening stations log the same decoded payload, group unique
broadcasts by sender and submission before comparing them against receiver
counts—and remember that request number 1 is numbered locally at each sender.

Measure a single burst
----------------------

In the three longer-payload configurations, every application byte is the
ASCII character ``A``, logged in hexadecimal as ``41``; counting hex pairs
after ``data`` confirms the payload size. Each receiving application also
reports the source MMSI, carrier frequency, designated area code (DAC), and
function identifier (FI), the last two of which identify the binary
application format.

.. list-table::
   :header-rows: 1

   * - Access
     - Bytes
     - Start (s)
     - Radio end (s)
     - Receiver
   * - RATDMA
     - 40
     - 132.160000
     - 132.205833
     - Shore
   * - FATDMA
     - 100
     - 121.653333
     - 121.749167
     - Ship 0
   * - ITDMA
     - 40
     - 4627.813333
     - 4627.859167
     - Shore

Subtract the radio start time from its end time. Each 40-byte message takes
about 45.83 ms of its two reserved slots (53.33 ms). The 100-byte message
takes about 95.83 ms of its four slots (106.67 ms). Receive timestamps in the
log add a few microseconds of propagation delay; the same radio durations are
also tabulated in ``examples/ais/README.md``.

Return to :doc:`../../access/doc/index` and compare the two 40-byte cases,
RATDMA and ITDMA. The bursts last almost the same time. How long does each
sender wait for a chance to transmit?
