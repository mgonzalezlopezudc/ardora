When does reserving an acoustic channel help?
=============================================

Two sensors have long readings ready for a buoy. Each can hear the
buoy, but sound takes time to reach the other sensor. If both send
at once, how much airtime will a collision waste?

A short request can also collide. Its advantage is the time left
to try again. This experiment measures what that opportunity costs
when the channel is quiet and what it buys when several sensors
compete.

In Slotted Floor Acquisition Multiple Access (Slotted FAMA), the
sensors risk a short request before committing to a long transmission.
Compare that bargain with sending immediately under ALOHA. Count how
many readings arrive and ask whether they are still useful.

.. video:: acousticfama-packets.mp4
   :width: 100%
   :align: center

``Fama``, run 0. Follow the request, clearance, data and acknowledgment for
each sensor. The animation selects two completed exchanges and skips
intervening attempts.

How a reservation buys a quiet interval
---------------------------------------

Consider two sensors that can both reach a common sink, each relying solely on
its own local view of the acoustic medium. Even if one sensor senses silence, a
competing signal from the other may already be traveling toward the sink. When a
collision strikes late in a long data frame, almost the entire transmission time
is wasted.

With Slotted FAMA the sender first asks for the floor, meaning the
right to transmit. Its **request to send** (RTS) is short. The sink
answers with a **clear to send** (CTS). A neighbour that missed the
request can still hear the answer and defer. Two simultaneous requests
can still collide.

How long must the slot last? The last bit of the control frame has
to arrive before a peer acts at the next boundary. ARDORA reserves
a control-frame budget and a guard in addition to the longest flight.

.. math::

   T_{\mathrm{slot}} \ge T_{\mathrm{control}} + \tau_{\max} + T_{\mathrm{guard}}.

Try the :ref:`access calculator <maritime-explorer-mac>` with a 150 m
maximum path. At 1,500 m/s that is a 100 ms flight. With 250 ms each
for control and guard, the minimum is 600 ms. The default MAC allows
up to **500 ms** of propagation, so it requires a full second with
those same budgets. Moving the nodes closer leaves that configured
allowance unchanged.

A long data frame can occupy multiple slots. For unicast, follow the
request, clearance, data and acknowledgment in order. A **broadcast**
in the :doc:`capstone </showcases/maritimecapstone/doc/index>` uses
a different rule. With no single addressee to grant the floor, the
broadcast can go straight into a contention slot.

Where does the next reading go?
--------------------------------

Two sensors taking one reading each every two seconds offer one
packet per second between them. To keep up, the sink must finish
one successful exchange per second on average. Count the boundaries
used for the request, reply, data and acknowledgment in the video.
How many other readings can become ready during that time?

When service falls behind, readings wait in a queue. A finite queue
can fill and drop them. If you let the simulation continue after
sampling stops, the sink has time to catch up. That can raise delivery
even while the readings arrive tens of seconds late. A lost ALOHA
packet never enters the delay average. Read the two plots together.

Setting up a fair comparison
----------------------------

The sink sits midway between the two sensors in a symmetric line topology. At
the shorter range setting, each sensor is 150 m from the sink and 300 m from its
peer; doubling the range doubles both propagation delays (300 m to the sink and
600 m between sensors). This layout highlights why receiver-side coordination
matters: even when direct peer sensing is slow, a sensor can still learn of a
competitor indirectly through the sink's CTS reply.

.. figure:: media/qtenv-acousticfama.png
   :align: center
   :width: 90%
   :alt: Qtenv view of the AcousticAccessComparison network showing sensorA on the left, sink in the center, and sensorB on the right, with configurator and radioMedium below.

   Qtenv view of the :ned:`AcousticAccessComparison` network. Placing ``sink``
   between ``sensorA`` and ``sensorB`` makes both sensor-to-sink paths equal
   while doubling the inter-sensor distance that separates the two contenders.

Each sensor sends to its own UDP port at the buoy. A 192-byte reading plus the
UDP and IPv4 headers fills the 220-byte MAC payload exactly. Each reading fits
in one frame.

With :ned:`AcousticInterface` the sender can start with the data. With
:ned:`AcousticFamaInterface`, :ned:`AcousticFamaMac` first asks the buoy for
permission. The sink at each port counts the readings that survive the
exchange. Compare the two counts before adding them. If one sensor wins most
of the reservations, the combined delivery rate hides how little the buoy
learns from the other.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 57-71

The first sensor starts at 1 s, while the second starts at 1.35, 2, or 2.5 s.
Each starting phase is paired with a fixed seed and evaluated identically under
both access methods. Combining the three relative phases with two ranges and two
offer intervals produces twelve runs per protocol—three paired observations per
plotted condition. Interpret these results as a controlled comparison across
selected starting phases rather than a random sample of all possible arrival
processes.

What happens after a failed request?
------------------------------------

Under Slotted FAMA, a sender whose RTS goes unanswered backs off and retries.
Every failed reservation still consumes channel airtime without delivering
application bytes. Here, a retry limit of three and a queue capacity of eight
packets bound the backlog a sensor can accumulate while new observations arrive
during an ongoing negotiation.

Traffic generation stops at 21 s, yet the simulation runs until 240 s. A
reading can arrive more than 21 s after it was generated. It waits behind
earlier readings and then the sender has to reserve the channel. The last
flight through water takes just 0.1 s at 150 m or 0.2 s at 300 m. Even the
mean delay can therefore exceed the entire period in which the sensors
produced readings.

For time-critical telemetry, supplement raw delivery ratio with a timeliness
metric such as the fraction of distinct observations delivered within one offer
interval of creation. Delays that look benign in an aggregate delivery total can
dominate a freshness-constrained metric. When comparing electrical energy, keep
the full 240 s observation horizon consistent across profiles because idle
listening after traffic ceases still draws power.

Inspecting Slotted FAMA control messages in Qtenv
-------------------------------------------------

Launch ``Fama`` in Qtenv and run to ``16 s`` to watch repeated slotted
RTS/CTS reservation handshakes across both sensors in the packet log:

.. figure:: media/qtenv-fama-messages.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Fama at 16 s showing repeated FAMA control RTS and CTS messages across sensorA, sensorB, and sink in events #154 through #213.

   Live Qtenv view of ``Fama`` at ``16 s``. The packet log captures alternating
   ``FAMA control`` handshakes (protocol ``Acoustic Slotted FAMA``) across
   events ``#154`` to ``#213``—including ``sensorB`` and ``sensorA`` requests
   (RTS) and ``sink`` grants (CTS) overheard by the competing peer to reserve
   subsequent data slots.

In Qtenv’s packet log both the request and the reply appear as ``FAMA
control`` under ``Acoustic Slotted FAMA``. Each radio that overhears a frame
has its own row. Look for the CTS at the other sensor. If it missed the reply,
it cannot use that reply to decide to wait.

Running the showcase
--------------------

Run from
``showcases/acousticfama``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in Aloha Fama; do
       ardora --debug -u Cmdenv -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

Results
-------

.. figure:: figures/fama-delay.svg
   :align: center
   :width: 100%
   :alt: Slotted FAMA increases delivery and delay for each range and interval.

   Paired results across the three relative source phases for each range and
   offer interval. Delivery averages all runs, whereas mean delay excludes the
   ALOHA run with zero deliveries in each pair.

At 150 m with a 2 s offer interval, delivery averages 37% for ALOHA versus 85%
for Slotted FAMA, while mean delay across runs with deliveries rises from
0.893 s to 72.054 s. In this synthetic workload, Slotted FAMA trades reservation
overhead and substantial queue-draining latency for markedly higher packet
delivery over the full 240 s horizon.

Short-range tone access
-----------------------

A complementary short-range experiment compares ALOHA, Slotted FAMA, and
synchronized binary tone access at 38 m and 75 m sensor-to-sink ranges. All three protocols share the
25 kHz data band, while the tone MAC offloads contention onto a separate
11.52 kHz tone band (with the tone radios included in its total electrical
energy accounting).

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in AlohaShortRange FamaShortRange ToneShortRange; do
       ardora -u Cmdenv -f tonecomparison.ini -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py --short-range "$result_dir"

At 75 m with a 2 s offer interval, the three paired runs average 97% delivery
for binary tone access compared with 85% for Slotted FAMA. At an 8 s interval,
both protocols deliver 100% of offered packets, with the tone profile consuming
91.64 J compared with 83.48 J for Slotted FAMA. These figures reflect the
configured electrical power profiles and an ideal synchronized clock.

All paired measurements are tabulated in the :download:`README <../README.md>`.
