.. _relay-timers-in-depth-based-routing:

26. Flooding and depth-based routing
====================================

.. image:: ../chapter-art/users-guide/relay-timing.webp
   :class: chapter-art
   :width: 100%
   :alt: A shallow relay forwards a packet. Its acoustic signal spreads toward a deeper relay that has yet to transmit.

A receiver can relay a packet toward a surface sink. In depth-based routing
(DBR), positive upward progress makes a relay eligible.
When several receivers qualify, forwarding every copy wastes airtime and
can cause interference. A timer can give the relay making the most progress
a chance to forward first.

Two relays pick up the same seabed reading. The shallower relay has less
water left to cross, but the deeper one hears the reading first and starts
its timer earlier. If a relay hears a suitable forwarded copy before its
own deadline, it can cancel its transmission. This is **suppression**.

The example follows both local deadlines and the copies' arrivals at the
buoy. It shows why failure to suppress a relay does not necessarily mean
the copies collide, and uses ARDORA's ``DbrDense`` experiment to test the
timing predictions.

Two listeners start different clocks
-------------------------------------

.. figure:: /showcases/underwaterrouting/doc/figures/dense-forwarding.svg
   :width: 100%
   :alt: Flooding uses both relays. With the default depth timers only relay A forwards. The sink is 20 m below the surface.

   Read the depths on the right. A is closer to the surface, but B
   is closer to the source. Which relay hears the original first?

The source is 200 m deep. A is 100 m deep and B is 130 m deep.
Each is 20 m horizontally from the source, on opposite sides.
Use the :doc:`slant range <at-sea>` to get the travel time.
At 1,500 m/s the path to A takes about 68 ms and the path to B
about 49 ms. The :doc:`98-byte DBR frame <architectures>` lasts 50 ms.

The source starts at 1 s. B has the complete packet at **1.098534 s**.
A gets it at **1.117987 s**. B has already been waiting for about
19.45 ms when A starts its timer. Both timers run from local receipt.
Starting both at the source's transmission time would erase that lead.

How depth turns into a delay
-----------------------------

Depth-based routing (DBR) favours upward progress. It uses depth as a
local proxy for progress towards a surface sink. It does not by itself
guarantee that a complete route to that sink exists. Subtract the
relay's own depth from the depth in the incoming packet. A gains
100 m toward the surface, B only 70 m. In this experiment the
advertised depths agree with the physical depths.

ARDORA's DBR timer for eligible relays is

.. math::

   H(p) = \frac{2 R}{c} \frac{R-p}{\delta},
   \qquad 0 < p \leq R.

Here :math:`p` is upward progress, :math:`R` is the range assumed
by the timer and :math:`c` is the assumed sound speed. Use metres
and seconds throughout. The first factor is a round trip over
range :math:`R`. The second counts how many steps of size
:math:`\delta` separate the relay's progress from the maximum.
Every extra step of progress saves one round trip of waiting.

Try :ref:`the timer calculator <maritime-explorer-dbr>` with
:math:`R=150` m, :math:`c=1500` m/s and :math:`\delta=30` m.
One round trip takes 200 ms. A's hold is 333.33 ms and B's is
533.33 ms. The 30 m difference in progress gives A a 200 ms
advantage in holding time. After B's earlier reception, A still
has **180.55 ms** in hand.

.. figure:: relay-deadline.svg
   :width: 100%
   :alt: A starts forwarding at 1.4513 s. B finishes receiving that copy at 1.5347 s, about 97 ms before its own planned transmission at 1.6319 s.

   B can cancel only once it knows which reading it has heard.
   Follow the sound from A to B, then allow time for the complete
   frame. The dashed marker shows what B would have done in silence.

The relays are 40 m apart horizontally and 30 m vertically. Sound takes 33.33
ms to cross that 50 m path. B also needs the full 50 ms frame before it can
identify a copy. A must therefore start more than **83.33 ms** ahead of B
to finish before B's timer expires.

The suppression condition is local to B. A's complete copy must arrive
before B's deadline. A's arrival at the buoy does not itself tell B to
cancel. Here B has another 97.21 ms to spare. It recognises the source and sequence
number, sees that A is shallower and cancels its own transmission. The buoy
receives the reading at 1.556295 s.

Two ways a shorter timer can cost more
---------------------------------------

Increase :math:`\delta` to 60 m. A's timer advantage halves to
100 ms. After accounting for the difference in arrival times,
only 80.55 ms remain. That falls **2.79 ms short**. B starts sending
while the last part of A's copy is still arriving. Does that mean
the copies collide at the buoy?

.. figure:: relay-arrivals.svg
   :width: 100%
   :alt: At the sink the two 50 ms copies are separated by a gap of 50.11 ms for a 60 m timer scale. For a 150 m scale they overlap by 9.89 ms.

   Each row starts when A's first bit reaches the sink. Read the
   separation between the bars within a row. The absolute arrival
   times differ between runs.

The sink is 20 m deep, directly above the source. B's path to it
takes about 19.56 ms longer than A's. **Add** this difference to
the lead at transmission. Now the starts are 100.11 ms apart.
Both copies arrive intact. One is redundant.

At :math:`\delta=150` m the timer advantage shrinks to 40 ms.
Subtract 19.45 ms at the relays and add 19.56 ms on the way to
the sink. The arrivals start only 40.11 ms apart. They overlap
for 9.89 ms, and the configured receiver loses both. A different
receiver or power imbalance could change the decoding outcome.
The :doc:`reception chapter <reception>` explains why.

.. admonition:: Where does B stop cancelling?

   Compare 55 and 60 m.
   With these paths A needs a timer advantage greater than
   19.45 + 83.33 = 102.78 ms. Solving
   :math:`0.2 \times 30/\delta = 0.10278` puts the boundary near
   **58.4 m**. This prediction assumes immediate access, equal frame
   lengths, fixed endpoints and successful reception at B. A busy
   channel could delay A. A longer frame would leave B less time.

Try 150 m of upward progress with a 300 m range, 50 m timer scale
and sound speed 1,500 m/s. Check that the hold is 1.2 s. Doubling
the scale halves the hold to **0.6 s**. Set progress to zero.
The relay declines to forward, so there is no timer to calculate.
The separate motion calculation shows how far an autonomous
underwater vehicle (AUV) can travel between position measurements.

.. raw:: html
   :file: ../instruments/dbr.html

Configuring the holding time in ARDORA
--------------------------------------

After :doc:`/install`, start in the ARDORA root. The INI parameter
takes **millimetres**. Each run offers the same three readings at
1, 6 and 11 s. Separate directories keep one run from overwriting
another.

.. code-block:: bash

   cd showcases/underwaterrouting
   runs=$(mktemp -d)
   for scale in 30000 55000 60000 150000; do
       ardora --release -u Cmdenv -c DbrDense -r 0 \
           "--*.*.app[0].dbrDeltaMm=$scale" --result-dir="$runs/$scale" \
           --cmdenv-express-mode=false >"$runs/$scale.log" || exit 1
       echo "$scale mm"
       grep -E 'relayB.app\[0\] (cancelled|relaySubmitted) |sink.app\[0\] (sinkUnique|duplicate) ' \
           "$runs/$scale"/*.sca
   done

.. list-table:: Counts over 16 seconds, run 0
   :header-rows: 1

   * - Scale
     - B cancels
     - B forwards
     - Unique at sink
     - Extra copies at sink
   * - 30 m
     - 3
     - 0
     - 3
     - 0
   * - 55 m
     - 3
     - 0
     - 3
     - 0
   * - 60 m
     - 0
     - 3
     - 3
     - 3
   * - 150 m
     - 0
     - 3
     - 0
     - 0

Where would you look next?
---------------------------

The counters answer different questions. A unique delivery measures
useful sink reception. A duplicate measures another accepted copy of a
reading already received. Neither alone identifies every relay decision.

Zero duplicates can mean that suppression worked perfectly or that
the sink heard nothing useful. Read the unique count alongside it.
To explain why B stayed silent, check ``cancelled``. If B never
started a timer, check its reception and its depth input.

Flooding offers another baseline. Each relay forwards the first copy once.
In the dense routing example this sends nine frames for three readings,
while DBR sends six and still delivers three unique readings. The additional
flooding copies cost airtime but can provide a backup when one path fails.
The result depends on the geometry and does not establish that DBR is always
more reliable. See the :doc:`routing experiment
</showcases/underwaterrouting/doc/index>` for sparse, dense and void controls.

Exercises and next step
-----------------------

1. A source at 200 m depth sends to relays at 100 and 130 m. Their upward
   progress is 100 and 70 m. Both qualify if the permitted range includes
   them. The 100 m relay gets the shorter hold in the example.
2. In the 60 m timer-scale run, B forwards three times and the sink gets
   three unique readings and three extra copies. At 150 m, B still forwards
   three times but the sink gets none. A zero duplicate count alone therefore
   cannot show successful suppression.
3. Run the four timer scales above and compare ``cancelled`` with the sink's
   unique and duplicate counts. Inspect the relay arrival timeline if a
   count differs. :doc:`Chapter 27 <geographic-routing>` asks how a
   position estimate and target direction change eligibility.
