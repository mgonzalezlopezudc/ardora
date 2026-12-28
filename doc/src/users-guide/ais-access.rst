9. Sharing the AIS channel
==========================

.. image:: ../chapter-art/users-guide/ais-access.webp
   :class: chapter-art
   :width: 100%
   :alt: Two vessels approach opposite sides of a rocky headland below a hilltop radio station.

Two ships send reports in the same slot. Both signals reach one coast
station, while only one reaches another. Predict what each station can
decode. Could either ship have known about the other before sending?
A common clock gives them the same slot boundaries. It does not give them
the same view of the channel. The report contents and their use in tracking
were introduced in :doc:`Chapter 8 <ch-ais>`.

How AIS organizes time and channels
-----------------------------------

How can ships share a channel without a central scheduler? The slot grid
follows Coordinated Universal Time (UTC). Ships can learn its timing
in different ways. In ``MixedFleet`` the Class B carrier-sense station
``ship[2]`` cannot use a direct UTC source. It can align its clock
by listening to other stations. In **time division multiple access**
(TDMA), different stations take turns on the same frequency.
Terrestrial AIS uses two 25 kHz VHF channels. **AIS 1** is centred
at 161.975 MHz and **AIS 2** at 162.025 MHz. Both use Gaussian
minimum shift keying (GMSK) at 9,600 bit/s. Each channel has
**2,250 slots per UTC minute**. Divide the minute by the number
of slots to find the duration of one slot.

.. math::

   T_{\text{slot}} = \frac{60\text{ s}}{2{,}250} \approx 26.667\text{ ms}

That interval spans 256 bit periods at 9,600 bit/s. Only part of it
carries the report. The transmitter needs time to ramp up, the receiver
needs a training sequence and frame boundaries, and the frame includes
a checksum. A guard interval leaves time between bursts.
A routine position report fits in one slot. A longer binary broadcast in these examples can occupy
up to three consecutive slots from a ship or five from shore. A
sender needing two adjacent slots cannot join two isolated gaps.

How many ships will fit?
~~~~~~~~~~~~~~~~~~~~~~~~~

.. admonition:: Demand from a fleet reporting every ten seconds

   Take 100 ships, each sending one single-slot report every ten seconds.
   Together they need 600 slots per minute. Shared evenly between AIS 1
   and AIS 2, that is 300 of the 2,250 slots per channel, about 13%.
   At 750 ships the same calculation consumes both grids completely.

Would ship 751 necessarily fail? Two groups far enough apart can
reuse a slot without disturbing each other's local receivers. A
high receiver with both groups in view might then hear a collision.
Conversely, even the smaller fleet can have overlaps. This calculation
counts demand for a fixed cadence. Real schedules include other
messages, changing reporting rates and stations with different
knowledge of occupied slots.

Who chooses the next slot?
~~~~~~~~~~~~~~~~~~~~~~~~~~~

Read the four access methods as answers to four different requests.
There is no harbour-wide booking office. Each listener keeps its
own map of the slots it believes other stations will use.

* **I report regularly.** With self-organizing TDMA (SOTDMA), a
  station builds a local map, chooses opportunities near its nominal
  times and announces future use in its reports. The autonomous
  examples start with a minute of listening.
* **I have an unscheduled message.** With random access TDMA
  (RATDMA), the sender draws from the candidates in its local map.
  Two stations can draw the same slot.
* **I know I will need an extra transmission.** Incremental TDMA
  (ITDMA) lets a station announce a future burst by giving a slot
  offset in an earlier report. A listener can therefore avoid that
  slot even if it is silent now.
* **I need a repeating block for a shore service.** With fixed access
  TDMA (FATDMA), a base station can advertise the allocation in a
  Message 20. Stations that decode it can plan around the block.

.. figure:: maritime/ais-tdma-slots.svg
   :width: 100%
   :alt: Diagram of the 2,250-slot AIS minute frame comparing SOTDMA, RATDMA, ITDMA, and FATDMA access schemes.

   The four rows are schematic. In the ITDMA row the announcing
   report and the later burst start 28 slots apart, or about
   0.747 s. This announcement leaves the intervening slots available
   for other uses.

Where does the Class B CS station fit? It listens briefly for energy
in a candidate slot before transmitting. That check can catch an
unannounced transmission nearby. A more distant ship can still be
close enough to interfere at the coast station.

Why two good clocks can still give a collision
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Ships A and B can both reach shore, but cannot hear one another.
These ships are **hidden terminals**. Both clocks agree that the next
slot is 104 on AIS 1. A has announced its plan to use it. Shore
heard the announcement. What did B hear?

.. figure:: maritime/slots-at-shore.svg
   :width: 100%
   :alt: On one channel A plans to use slot 104. B sees no reservation there and also selects it. Both bursts reach shore in slot 104.

   Read down the highlighted column. First inspect the two plans,
   then the signals that actually arrive. If one signal arrives
   much stronger than the other, shore might still decode it.

B acts on a gap in its own map. The overlap at shore tells us that
two signals arrived together. To find out why, inspect what B had
decoded before choosing. A headland could separate the ships in the
real world. In a simulation, check the propagation model before
assuming that a headland drawn on a chart blocks radio waves.

A second coast station might hear A alone. **Both stations hear a busy
slot** when A transmits. Only the first hears the competing signal
from B. The second can decode A if the signal is strong enough. At
the first, check the signal powers and overlap before predicting which
report, if any, survives.

Try the :doc:`satellite AIS experiment </showcases/ais/space/doc/index>`.
The large footprint of a satellite puts many more simultaneous users
in view. Compare the reports available to the two coast stations
together with those decoded in orbit.

Why are ten-second reports sometimes closer together?
-----------------------------------------------------

The reporting interval sets a rhythm. Ships need some freedom to
avoid slots that their neighbours already use. The **nominal slot**
is the centre of a selection window. The **chosen slot** is the
one in that window where the radio actually starts.

Consider autonomous Class A entry on two channels. For this example,
number slots from the end of the listening minute. At 2,250 slots per
minute, a ten-second reporting interval gives a **nominal increment**
of 375 slots. If the first nominal slot is 100, the second is 475.
Ten percent of 375 is 37.5, so the first window includes whole slots
63 through 137. The second includes 438 through 512.

.. figure:: maritime/ais-entry.svg
   :width: 100%
   :alt: The windows have centres 100 and 475 on alternating channels. Choosing slots 130 and 460 gives a separation of 330 slots.

   The centres stay ten seconds apart. Choosing late in the first
   window and early in the second gives 330 slots, or **8.8 s**,
   between transmissions. These choices illustrate the arithmetic.

If you centred the second window 375 slots after the first actual
transmission, you would put it at 505. That would carry a local
scheduling adjustment into the next nominal time. Preserve the
nominal start when reconstructing the plan from a trace.

AIS modelling in ARDORA
-----------------------

ARDORA implements a subset of ITU-R M.1371-6 framing, access
procedures and payload encoding. Its packet-level scalar radio
represents received power in the listening band. Two listeners can
make different decisions about one transmission because they hear
different combinations of signals.

A harbour with three transponders
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``examples/ais/omnetpp.ini``, ``MixedFleet`` inherits the ship
positions from ``LocalHarbor``. The following three lines select
the access methods. Identify the ship that must find an opportunity
by listening for carrier activity.

.. code-block:: ini

   *.ship[0].profile = "classA"
   *.ship[1].profile = "classBSo"
   *.ship[2].profile = "classBCs"

Start the network and watch the ship that listens before sending,
``ship[2]``. Which event would convince you that the coast station
knows its position?

.. code-block:: sh

   cd examples/ais
   ardora --release -u Qtenv -c MixedFleet -r 0

Watch the first minute. The shore transmitter starts at 10 s.
The vessels are listening while they learn about other stations.
In run 0, ``ship[1]`` starts transmitting at 60.080 s, ``ship[2]``
at 60.269 s and ``ship[0]`` at 61.013 s. Pause just as the last of
these starts. Can shore have decoded the whole report yet?
Shore may already have the first two reports. To obtain a position
from the third, it must receive and decode the complete frame and
find a usable position in it.

To follow the same vessel across logs, record both its name in the
simulation and its **Maritime Mobile Service Identity** (MMSI).
The nine-digit MMSI travels in the message. The module index stays
in the simulator. Here ``ship[0]`` sends as ``244001001``. A fleet
with a different ordering could put that identity at a different
index.

Find three components in the network description.

* :ned:`AisVessel` models a shipboard transponder. Its profile parameter
  selects **Class A** (``classA``), **Class B self-organizing TDMA**
  (``classBSo``), or **Class B carrier-sense TDMA** (``classBCs``, which
  listens briefly before transmitting in free slots without reserving future
  ones). Give each vessel a unique MMSI and a mobility module.
* :ned:`AisShoreStation` models a coastal shore station capable of emitting UTC
  time reports, shore commands, and FATDMA slot reservations.
* :ned:`AisRadioMedium` connects all stations over a shared VHF medium
  anchored to a geographic coordinate system so latitude, longitude, course,
  and antenna heights map accurately to radio geometry.

.. figure:: maritime/ais.webp
   :width: 85%
   :alt: Qtenv shows the shore station above a grid of 101 vessels.

   The ``CompareLowLoad`` run in ``showcases/ais/trafficdensity`` places one
   Class B self-organizing vessel among 100 Class A ships around a shore
   station. Because channel occupancy is local to each receiver, a slot that
   looks idle to one vessel can already be busy at shore.

Measuring the first two transmissions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Now change how the Class A station enters the network. In
``examples/ais/omnetpp.ini``, the vessel in ``MixedFleet`` is
``ship[0]``. Add the following setting under ``[Config MixedFleet]``
or pass it on the command line as shown below.

.. code-block:: ini

   *.ship[0].mac.randomizeEntryNominalStart = true

With the default value of ``false`` the first nominal start is fixed.
With ``true`` it can fall up to 375 slots after the listening minute
in this example. The chosen slot can fall later still. The station
can only choose among slots still ahead of it. Assigned transmissions
follow their own scheduling rules.

From ``examples/ais``, record both runs.

.. code-block:: sh

   results=$(mktemp -d)
   for entry in false true; do
       ardora --release -u Cmdenv -c MixedFleet -r 0 \
           "--*.ship[0].mac.randomizeEntryNominalStart=$entry" \
           --result-dir="$results/$entry"
   done

Look for the first two transmissions in
``ship[0].radio.transmitter``, using ``transmissionState:vector``.
Read the timestamps where the state changes from 1 (idle) to 2
(transmitting). The return to 1 marks the end of the same burst.
In run 0 the starts move from **61.013 and 71.227 s** to **70.187
and 80.427 s**. These are actual transmissions in one seeded run.
The two gaps are about 10.21 and 10.24 s. The nominal reporting
interval is still ten seconds.


Exercises and sources
---------------------

1. Calculate the duration of 40 slots. The answer is about 1.067 s.
   Calculate from 60 s divided by 2,250 rather than repeatedly adding a
   rounded slot duration.
2. A announces a reservation **for** slot 104. Shore and ship C decode it,
   while B does not. Before any other observations, which maps contain
   that reservation? Shore and C can record it. B cannot infer it from
   the missed announcement. A subsequent overlap at shore does not by
   itself tell us whether either report decoded.
3. Run the two ``MixedFleet`` entry settings above and record the first
   two transmission starts for ``ship[0]``. Compare each gap with the
   ten-second nominal interval. If the values differ from the stated
   run 0 observations, check the seed, configuration and transmitter
   vector before concluding that the scheduling rule has changed.

The `ITU-R M.1371-6 recommendation
<https://www.itu.int/rec/R-REC-M.1371-6-202602-I/en>`_ defines the
terrestrial AIS slot and access procedures. ARDORA implements a subset.
See the :doc:`radio implementation guide <../developers-guide/ch-maritime-radio>` and the
:doc:`AIS reception showcase </showcases/ais/phy/doc/index>` for model
coverage and reception limits. For a ship sharing its transmitter with
additional VHF data services, continue with :doc:`Chapter 10 <ch-vdes>`.
