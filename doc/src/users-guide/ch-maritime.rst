.. _ug:cha:maritime:
.. _maritime-networks:

4. Our first maritime network
==============================

.. image:: ../chapter-art/users-guide/ch-maritime.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends a reading by sound to a buoy. The buoy forwards it by radio to a station across the bay.

The instrument is 25 m from the buoy. At 1,500 m/s the sound takes
16.7 ms to reach it. A colleague offers two ways to reduce the wait
for the first reading. Move the buoy directly overhead or double the
modem's bit rate. Which would you choose?

Draw two marks on the buoy's timeline. The first is when the receiver
hears the start of the frame. The second is when it has enough bits to
deliver the packet. Moving the buoy shifts both marks. Sending the
bits faster changes the distance between them.

.. _two-journeys-through-the-book:

We will time the link twice. First give the sensor everything it needs
to transmit immediately. Then put it in deeper water and make it learn
the address of its neighbour. Finally, keep that second underwater link
fixed while changing the way the buoy reaches shore.

.. _how-long-did-delivery-take-and-how-old-is-the-reading:

Where does a packet spend its time?
-----------------------------------

For one successful hop with no processing delay, start the clock when the packet enters
the queue and stop it when the last bit arrives. The elapsed time has
three parts.

.. math::

   T_{\text{total}} = T_{\text{wait}} + T_{\text{tx}} + T_{\text{prop}}

* **Waiting** (:math:`T_{\text{wait}}`). How long did the packet spend in
  the queue or waiting for the channel?
* **Transmission**. Sending :math:`L` bits at :math:`R` bits per second
  takes :math:`L/R` seconds. Add any fixed preamble sent separately.
* **Propagation** (:math:`T_{\text{prop}} = d/c`). How long did each bit
  take to travel distance :math:`d` at speed :math:`c`?

For a gateway that waits for the entire frame, repeat the calculation
for each hop and add any processing time between hops.

Propagation time and frame duration
-----------------------------------

Predict the first result of the tutorial. Suppose the sensor starts a
frame at 1 s. The sound takes 25 / 1,500 = 0.0167 s to travel to the
buoy. That puts the **start** of reception at 1.0167 s. The receiver
still needs the rest of the frame.

* The application supplies 48 bytes. The simulated protocols and modem
  add 63 bytes. Sending 111 × 8 bits at 10,000 bit/s takes 88.8 ms.
* A 100 ms preamble lets the receiver detect and synchronize with the
  transmission. The transmitter occupies the channel for 188.8 ms.
* The trailing edge takes the same 16.7 ms to travel. The complete
  frame arrives at about **1.2055 s**, a delay of **205.5 ms**.

.. figure:: arrival.svg
   :width: 100%
   :alt: The sensor sends a preamble from 0 to 100 ms and frame bits until 188.8 ms. Both intervals shift by 16.7 ms at the buoy, ending at 205.5 ms.

   Times are relative to the start of transmission. The sensor is still
   sending when the buoy begins receiving. Add the travel time once to
   the total time on the channel.

The 63 bytes of overhead come from UDP (8), IPv4 (20), the acoustic
medium access control header (23) and the physical header (12).
The fixed preamble takes longer than all 111 bytes put together.
Even a modem that sent the frame bits instantaneously would still
need 100 ms for the preamble and 16.7 ms for propagation here.

Try the two proposals on paper. Moving the buoy cuts the path to 15 m.
Doubling the bit rate leaves the distance and preamble unchanged.
Write a prediction for each before running the comparisons.

The sensor and buoy in ARDORA
--------------------------------

Test the 205.5 ms prediction in ``tutorials/maritime``. In the network
``Step1AcousticLink``, locate the two endpoints of the 25 m path.
Read these lines from ``Step1`` in ``omnetpp.ini`` as the assumptions
behind the calculation.

.. code-block:: ini

   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 10kbps
   *.sensor.app[0].messageLength = 48B
   *.buoy.app[0].typename = "UdpSink"

In this network ``UdpBasicApp`` sends three datagrams at 1, 4 and 7 s.
INET's ``GlobalArp`` resolves the destination address locally. Both
:ned:`AcousticInterface` instances use the same :ned:`AcousticRadioMedium`.
Count packets at the receiving application. A trace of the transmitter
alone cannot tell us whether any of the three reached the buoy.

Follow :doc:`/install` for the release build. Start Bash in the ARDORA
root and keep this shell open for the rest of the chapter.

.. code-block:: bash

   source ./setenv
   results=$(mktemp -d)
   echo "$results"
   cd tutorials/maritime
   ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/base"
   ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/overhead" \
       '--*.buoy.mobility.initialX=0m'
   ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/fast" \
       '--**.wlan[0].bitrate=20kbps'
   for run in base overhead fast; do
       echo "$run"
       awk '/buoy.app\[0\] packetReceived:count / {print $NF, "packets"}
            /buoy.app\[0\] endToEndDelay:histogram/ {delay=1}
            delay && /^field mean / {print 1000*$3, "ms"; delay=0}' "$results/$run"/*.sca
   done

.. list-table:: Three runs with the same 48-byte payload and 100 ms preamble
   :header-rows: 1

   * - Run
     - Range
     - Bit rate
     - Packets received
     - Mean delay
   * - ``base``
     - 25 m
     - 10 kbit/s
     - 3
     - 205.5 ms
   * - ``overhead``
     - 15 m
     - 10 kbit/s
     - 3
     - 198.8 ms
   * - ``fast``
     - 25 m
     - 20 kbit/s
     - 3
     - 161.1 ms

The shorter path saves 6.7 ms. The faster modem saves 44.4 ms.
All three packets arrived in each run, so the means cover the same
workload. If a counter is zero, leave the delay undefined and check
the receiver before comparing means. The :doc:`tutorial
</tutorials/maritime/doc/index>` extends the path to 3 km so you can
test that case with different sensitivities.

.. admonition:: At what distance would you change your answer?

   Suppose you can shorten a path by 100 m without changing the modem.
   At 1,500 m/s you save 66.7 ms. That now beats the same rate increase.
   The break-even reduction is 1,500 × 0.0444 = **66.6 m**. This assumes
   the same 111-byte frame can be decoded at either rate on both paths.

A sensor, a gateway and a shore station in ARDORA
-------------------------------------------------

The sensor, buoy and shore station each run an application.
:ned:`MarineObservationSource` timestamps a reading. The buoy's
:ned:`MarineObservationGateway` accepts it on one interface and
submits it on another. :ned:`MarineObservationSink` counts distinct
readings at shore. Keep the first hop fixed and change the second.

Move the instrument to a depth of 150 m directly beneath the buoy.
This time the payload is a named observation. The sensor knows the
buoy's IP address, but it has to ask for the corresponding link-layer
address over the water. Draw three arrows for the request, reply and
data frame. Which direction does each travel?

Before running the model, fill in the last row of this comparison.
The preamble lasts 100 ms in both cases. Treat the address request and
reply as a serial exchange. Each frame has to arrive in full before the
next one starts.

.. list-table:: Two acoustic links with the same assumed sound speed
   :header-rows: 1

   * - Quantity
     - :doc:`Tutorial Step 1 </tutorials/maritime/doc/index>`
     - Gateway example
   * - Slant range
     - 25 m
     - 150 m
   * - Bit rate
     - 10 kbit/s
     - 1 kbit/s
   * - Address lookup
     - Local simulator lookup
     - Two 63-byte frames
   * - Data frame
     - 111 bytes
     - 97 bytes
   * - Time to receive the first packet
     - 205.5 ms
     - How long for all three frames?

The gateway example has a smaller data frame. Even so, its bits alone
take 776 ms to send. To isolate the effect of the surface link, compare
the two gateway runs below with each other. Switching from Step 1
to the gateway example changes range, rate, frame size and address
resolution together.

The buoy and shore station are 50 m apart. The radio configuration
uses INET's ``WirelessInterface`` with ``AckingMac``. This is a simple
comparison with Ethernet. We will examine the rules for sharing marine
radio channels separately.

.. code-block:: bash

   cd ../../examples/maritimegateway
   for cfg in AcousticToWired AcousticToRadio; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --cmdenv-express-mode=false \
           --result-dir="$results/$cfg" >"$results/$cfg.log" 2>&1 || break
       grep -E '^\*\* Event.*observation .*\.app\[0\]' "$results/$cfg.log"
   done
   grep 'Transmission started:' "$results/AcousticToWired.log" | cut -c1-150

Why does one reading take three crossings?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The first transmission is called ``arpREQ``. Where is the temperature
reading?

With the **Address Resolution Protocol (ARP)** the sensor broadcasts
a request for the link-layer address of the buoy. The reply travels
from buoy to sensor. Only then can the sensor send the reading to the
buoy. Tutorial Step 1 uses ``GlobalArp``, which looks up the answer
inside the simulator without sending these frames.

.. figure:: maritime/first-experiment-scenario.svg
   :width: 100%
   :alt: Request from 1 to 1.704 seconds, reply until 2.408 seconds and observation until 3.384 seconds. Each crossing includes 100 ms of propagation.

   Read the bars in time order. Each dark segment ends when the
   transmitter falls silent. The striped tail ends when the last bit
   reaches the other end. The first two crossings carry no temperature
   data.

.. admonition:: Time on the acoustic link

   Each 63-byte ARP frame takes 100 ms of preamble plus 504 ms for its
   bits. Add 100 ms for the last bit to travel 150 m. The request and
   reply together take **2 × 704 = 1,408 ms**.

   The reading contains 11 bytes of text, 23 bytes identifying and dating
   the observation, and 63 bytes of network and modem overhead. Sending
   97 bytes takes 776 ms. Add the preamble and travel time again for
   **976 ms**. The first two frames took longer together than the reading
   itself. If a later reading used a cached address and encountered no
   queueing, it would need just the last 976 ms. Check the sum for
   this first reading. Three preambles take 300 ms, the bits take
   1,784 ms and three crossings take 300 ms. Together they account
   for all **2,384 ms**.

What did the surface link change?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Look for ``observation`` at ``sensor.app[0]``, ``buoy.app[0]`` and
``shore.app[0]``. In each run the sensor samples at **1 s**.
Subtract that time from the log timestamp to get the delivery delay.

* **At the buoy**, both runs receive and forward the reading at 3.384 s.
  The underwater leg took 3.384 − 1 = **2.384 s**.
* **At shore over Ethernet**, the reading arrives at 3.384019 s.
  The end-to-end delay is **2.384019 s**.
* **At shore over radio**, it arrives at 3.384893 s.
  The end-to-end delay is **2.384893 s**.

Switching to radio added about **0.874 ms**. This difference
includes address resolution on the surface link too. In each 15 s run the buoy
accepted and submitted one record, and shore counted one unique reading
with 11 bytes of payload. With only one reading, neither run tells you
how long a second reading would wait behind the first.

If the reading is missing, find the last event you can confirm.

1. Check ``accepted`` at the buoy. If it is zero, check acoustic reception
   and the gateway's input address and port.
2. If the buoy accepted the reading, check ``submitted`` and ``queueWait``.
   A closed service window can keep a record waiting until it expires.
3. If the buoy submitted the record but shore counted no unique reading,
   check the surface route, destination address and UDP port.

To trace an observation by its persistent identity across multiple hops and
protocol translations, see :doc:`Chapter 37 <ch-observations>`.

How old is the reading on the display?
---------------------------------------

The delay of a delivered packet is fixed. The reading on the display
keeps getting older. Try this short log from an independent example.

* At **4 s** the sensor takes a sample. The buoy receives it at **6 s**.
* At **14 s** the sample reaches shore. Its delivery delay is 14 − 4 = 10 s.
* At **17 s** a duplicate arrives. It carries the same creation time,
  so the displayed reading is already 13 s old.
* At **19 s**, if no newer sample has arrived, the age is 15 s. The
  original delivery delay is still 10 s.

.. figure:: maritime/delay-vs-aoi.svg
   :width: 100%
   :align: center
   :alt: Timeline of a seabed sample created at 4 s, arriving at shore at 14 s with 10 s delivery delay, duplicated at 17 s with AoI 13 s, and queried at 19 s with AoI 15 s.

   Start the delay clock at 4 s and stop it at the first receipt.
   At 17 s the second copy still carries the original timestamp.
   The displayed reading has aged another three seconds since the
   first copy arrived.

The time since the newest available sample was taken is the **age of
information**. A late copy of an old sample cannot make the display
fresher. In :doc:`Chapter 43 <freshness>` we will use a full watch at a shore station
to measure how long a display stays useful.

Return to the missing sample
-----------------------------

In :doc:`Chapter 1 <network-at-sea>` a reading expired just before the buoy could
send it. The network in tutorial Step 2 uses the 25 m path from Step 1.
A 23-byte observation header and 10 bytes of text replace the 48-byte
payload. How much earlier does the first packet reach the buoy?

At 10,000 bit/s the reduction saves 15 × 8 / 10,000 = 0.012 s. The first
reading reaches the buoy at about **1.1935 s**. In the slow gateway run,
add five seconds to find the next opportunity at 6.1935 s. The sample
taken at 4 s with a two-second age limit expired at 6 s. The difference
we set out to explain is **193.5 ms**.

Would doubling the underwater rate save that sample? The preamble and
propagation time alone put the first departure after 1 s. The five-second
spacing therefore still puts the next opportunity after 6 s. Test a
different remedy in :doc:`Step 2 </tutorials/maritime/doc/index>`. Keep
the age limit at 2 s and reduce the spacing to 3 s. All three readings
should reach shore.

Choosing a second experiment
-----------------------------

We have accounted for every millisecond by assuming that each frame
arrived intact. To test that assumption next, turn to :doc:`Chapter 5 <reception>`.
For the underwater route, continue with :doc:`Chapter 13 <water-column>`. Use the list
below when you want to explore a particular question.

For a moving vehicle, first decide whose position matters. To control a
survey from uncertain onboard measurements, start with
:ref:`navigation and waypoint arrival <ug:underwater:guidance>`. To study
what vehicles can agree on after exchanging packets, start with
:ref:`cooperative missions <ug:underwater:cooperation>`. The
:doc:`maritime learning map </tutorials/maritime/doc/learning-map>`
compares the underlying channel and networking models.

Choose an experiment and open its directory from the ARDORA root. Replace
``NAME`` in ``ardora --release -u Qtenv -c NAME -r 0`` with the configuration
shown below the question. Switch to ``Cmdenv`` for batch runs. Check the iteration
variables before combining runs. Run 1 may change a parameter as well
as the random seed.

Which ships can the coast station hear?
   ``examples/ais``, ``MixedFleet``

Can a ship exchange data both directly with shore and via satellite?
   ``examples/vdes``, ``IntegratedVdes``

Which :doc:`VDES radios </showcases/maritime-osg-vdes/doc/index>` heard the frame?
   ``showcases/maritime-osg-vdes``, ``General``

How much noise does a hydrophone pick up?
   ``showcases/acoustic``, ``AmbientNoise``

How does a :doc:`dive look in 3D </showcases/maritime-osg-underwater/doc/index>`?
   ``showcases/maritime-osg-underwater``, ``Dive``

When can two seabed sensors transmit without interfering?
   ``showcases/acousticnetwork``, ``Csma``

When does a receiver expect a repeat of a JANUS acoustic message?
   ``examples/janus``, ``SingleRepeat``

Does a relay have a valid depth estimate?
   ``showcases/underwaterranging``, ``DbrLive``

Will a future contact open before expiry?
   ``showcases/dtncollection``, ``CollectionScheduledLate``

Which link delivers the freshest reading?
   ``showcases/maritimegatewayvde/adaptive``, ``ShoreSat``

For optional dependencies and former INET feature names, see
:doc:`/COMPATIBILITY` and the :doc:`migration guide <../migration-guide/index>`.

Read the network display
------------------------

The display observes the simulation. A line between two nodes might
show a radio signal or a completed application transfer, depending on
the selected overlay. Check the receiver log before counting deliveries.

.. tip::

   In Qtenv, open :menuselection:`View --> ARDORA palette` after the network
   loads. The selection takes effect immediately and Qtenv remembers it for
   later runs. Try ``examples/maritimegatewayvde`` to see the shore, sky,
   waterline and underwater gradient together.

   **Ría Atlantic** (the default) and **Nautical Chart** use 80% depth
   contrast. **Mar de Ardora** and **Twilight Horizon** use 100%. All four
   preserve the underwater hue as the water darkens with depth. Overhead
   and horizon views share one sea surface color. The shading illustrates
   depth and has no effect on propagation.

   The menu applies to the top-level 2D diagrams in the examples, showcases
   and tutorials. Image charts, the dedicated maritime canvas renderer and
   3D scenes keep their own artwork.

   Module names and queue counts automatically switch between dark and
   white text as their labels move across the background. Qtenv uses the
   color under the center of each label, so a buoy near the surface and a
   sensor in deep water can have different text colors. Changing the palette
   also updates the scene captions.

   Next to it, :menuselection:`View --> ARDORA icon style` switches physical
   node icons live between **Detailed 3D** (``ardora/detailed/``, the default),
   **Vector 3D** (``ardora/vector/``), and **Flat** (``ardora/flat/``) and
   remembers the choice across runs. Internal module blocks
   (``ardora/block/``) stay in the dark-tile block style.

When a receiver detects a signal, how much of the message can it
actually read? In :doc:`Chapter 5 <reception>` we will keep the path length fixed
and change what reaches the antenna.
