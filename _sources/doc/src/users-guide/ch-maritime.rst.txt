.. _ug:cha:maritime:
.. _maritime-networks:

4. Our first maritime network
==============================

.. image:: ../chapter-art/users-guide/ch-maritime.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends a reading by sound to a buoy. The buoy forwards it by radio to a station across the bay.

Sound takes 16.7 ms to cross the 25 m from the instrument to the
buoy. If the instrument starts sending a temperature reading at 1 s,
what will the buoy have received at 1.0167 s?

Only the beginning of the signal has reached it. Draw two marks on
the buoy's timeline, one for the start of reception and one for the
arrival of the last bit. Moving the buoy directly overhead brings
both marks forward. Doubling the modem's bit rate brings the second
mark closer to the first. Which change lets the buoy deliver the
complete reading sooner?

.. _two-journeys-through-the-book:

On a single hop the answer depends on the frame length and the
distance it travels. On the way to shore the reading may also have
to wait, first while the instrument learns the buoy's address and
later while the buoy serves other readings. We will measure each
delay separately so that we can explain the loss in
:doc:`Chapter 1 <network-at-sea>`.

.. _how-long-did-delivery-take-and-how-old-is-the-reading:

Where does a packet spend its time?
-----------------------------------

Follow the last bit of a packet from the sender's queue to the
receiver. Before that bit can arrive, three things must happen.

1. The packet **waits** for its turn in the queue and for access to
   the channel. Call this interval :math:`T_{\text{wait}}`.
2. The modem sends a preamble followed by :math:`L` bits at a rate of
   :math:`R` bits per second. The **transmission time** up to the
   instant the last bit leaves is :math:`T_{\text{preamble}} + L/R`.
3. That last bit crosses a distance :math:`d` at speed :math:`c`.
   Its **propagation time** is :math:`d/c`.

For one successful transmission with negligible processing time,
the delay from entering the queue to receiving the last bit is

.. math::

   T_{\text{total}} =
   T_{\text{wait}} +
   \underbrace{T_{\text{preamble}} + L/R}_{T_{\text{tx}}} +
   \underbrace{d/c}_{T_{\text{prop}}}.

Every bit has to cross the water, but most of those journeys overlap.
While the sender is transmitting the end of the frame, the receiver
may already be listening to its beginning. Following the last bit
shows why we add the propagation time only once.

At the buoy the reading enters another queue. Because this gateway
waits for the complete frame before forwarding it, we can add the
delays of the two hops and any processing time between them.

Propagation time and frame duration
-----------------------------------

In tutorial Step 1 the sensor can transmit as soon as the application
hands it a packet, so the waiting time is zero. Start the transmission
at 1 s. The leading edge of the preamble takes 25 / 1,500 ≈ 0.0167 s
to reach the buoy. That gives us the first mark on the receiver's
timeline, at **1.0167 s**.

To place the second mark, follow the transmitter until it falls silent.
It sends the 100 ms preamble first. The application supplies 48 bytes,
to which the protocols and modem add 63 bytes. Sending those 111 bytes
at 10,000 bit/s takes another 111 × 8 / 10,000 = 0.0888 s. The last
bit therefore leaves the sensor at **1.1888 s**.

By then the buoy has been receiving for about 172 ms, but the last bit
still has the full 25 m to travel. It reaches the buoy at approximately
1.1888 + 0.0167 = **1.2055 s**. Subtracting the start time of 1 s gives
a delay of **205.5 ms**.

.. figure:: arrival.svg
   :width: 100%
   :alt: The sensor sends a preamble from 0 to 100 ms and frame bits until 188.8 ms. Both intervals shift by 16.7 ms at the buoy, ending at 205.5 ms.

   Times are relative to the start of transmission. The sensor is still
   sending when the buoy begins receiving. Add the travel time once to
   the total time on the channel.

Why did the 48-byte application message become a 111-byte frame?
UDP adds 8 bytes and IPv4 adds 20. The acoustic interface then adds
a 23-byte medium access control header and a 12-byte physical header.
The same 63 bytes of overhead accompanied the 33 bytes of application
data in :doc:`Chapter 3 <at-sea>`, giving the 96-byte frame used in
the energy calculation.

Here the preamble takes longer than all 111 bytes put together. Even
if the modem could send the bits instantaneously, the buoy would still
have to wait 100 ms for the preamble and 16.7 ms for propagation.

Now compare the two proposals. Moving the buoy overhead cuts the
range from 25 m to 15 m. Doubling the bit rate halves the 88.8 ms
spent sending the bits, while the preamble still takes 100 ms.
Predict the complete delay in each case before running the experiment.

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

Doubling the bit rate saves **44.4 ms**, whereas moving the buoy
overhead saves **6.7 ms**. All three packets arrived in each run, so
the means cover the same set of packets. If no packets arrive, the
mean delay is undefined. The :doc:`tutorial </tutorials/maritime/doc/index>`
extends the path to 3 km so you can test how receiver sensitivity
affects delivery.

.. admonition:: How much shorter would the path have to be?

   For this frame, the faster modem saves 0.0444 s regardless of range.
   How far can sound travel in that time? At 1,500 m/s it covers
   :math:`1{,}500\times 0.0444 = 66.6` m. To save as much time by
   moving the receiver, we would have to shorten the path by **66.6 m**.

   The entire path in Step 1 is only 25 m. On a longer link we might
   be able to shorten the path by 100 m, saving 66.7 ms. Then moving
   the receiver would save more time. This comparison assumes that the
   receiver can decode the same frame at either rate on both paths.

A sensor, a gateway and a shore station in ARDORA
-------------------------------------------------

So far the buoy has been the destination. Now it must forward a
reading to shore. If we replace the cable from the buoy to shore with
a radio link, how much later will the laboratory receive the reading?

Follow one observation through three applications. At the instrument,
:ned:`MarineObservationSource` timestamps the sample. At the buoy,
:ned:`MarineObservationGateway` accepts it on one interface and submits
it on another. At shore, :ned:`MarineObservationSink` counts distinct
readings. Recording the time at all three points lets us tell which
part of the journey changed.

The new experiment places the instrument 150 m directly beneath the
buoy. The sensor knows the buoy's IP address, but it needs the
corresponding link-layer address to send the data frame. Unlike the
local lookup in Step 1, finding that address now requires an exchange
over the acoustic link. Draw three arrows for the request, reply and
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
   * - Time to receive the first data frame
     - 205.5 ms
     - How long for all three frames?

Be careful about which runs you compare. Between Step 1 and the
gateway example we changed the range, bit rate, frame size and address
lookup together. A difference in arrival time would tell us little
about the effect of any one of those changes.

To isolate the contribution of the surface link, run the gateway
example twice. In both runs the buoy and shore station are 50 m apart.
``AcousticToWired`` connects them by Ethernet. ``AcousticToRadio`` uses
INET's ``WirelessInterface`` with ``AckingMac``. This simple radio model
lets us compare the two paths before we study the access rules of a
particular marine radio system.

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

Look for the first transmission in the log. Its name, ``arpREQ``,
identifies a request sent by the **Address Resolution Protocol (ARP)**.
The reading is still waiting at the sensor.

The sensor broadcasts a request asking which link-layer address
belongs to the buoy's IP address. The buoy replies, and the sensor
uses the address in the reply to send the waiting reading. From the
reading's point of view, the entire request and reply exchange counts
as waiting time. From the channel's point of view, two frames have
already crossed the water.

.. figure:: maritime/first-experiment-scenario.svg
   :width: 100%
   :alt: Request from 1 to 1.704 seconds, reply until 2.408 seconds and observation until 3.384 seconds. Each crossing includes 100 ms of propagation.

   Read the bars in time order. Each dark segment ends when the
   transmitter falls silent. The striped tail ends when the last bit
   reaches the other end. The first two crossings carry no temperature
   data.

At 1,500 m/s the last bit takes 100 ms to travel 150 m. The
preamble also lasts 100 ms, so each crossing costs 200 ms plus
the time needed to send the frame bits.

* **Request and reply.** Each 63-byte frame takes 504 ms to send at
  1,000 bit/s, in addition to the preamble. Each crossing therefore
  takes 100 + 504 + 100 = 704 ms. The sensor learns the address
  1,408 ms after it sent the request, at **2.408 s**.
* **Reading.** The application provides 11 bytes of text and 23 bytes
  identifying the observation and recording when it was made. With
  the usual 63 bytes of overhead, the frame contains 97 bytes. Its
  crossing takes 100 + 776 + 100 = 976 ms, so the reading reaches
  the buoy at **3.384 s**.

We can now fill in the last row of the comparison. From the moment the
reading was ready at 1 s, the delay was

.. math::

   T_{\text{total}} =
   \underbrace{1{,}408}_{\text{waiting for ARP}} +
   \underbrace{876}_{\text{transmission}} +
   \underbrace{100}_{\text{propagation}} = 2{,}384\ \mathrm{ms}.

A later reading could take just 976 ms if the sensor still had the
address in its cache and the channel was free. For the first reading,
waiting for the address took longer than delivering the data frame.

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

Subtract the buoy's submission time from each shore arrival time.
The surface leg took about 0.019 ms over Ethernet and 0.893 ms over
radio. The difference, **0.874 ms**, includes address resolution on
the surface link. Both times are small compared with the 2,384 ms
the reading had already spent reaching the buoy.

In each 15 s run the buoy forwarded one reading and the laboratory
received it well within the one-minute deadline of
:doc:`Chapter 3 <at-sea>`. A single delivery tells us little about
how long a second reading might wait behind the first.

.. admonition:: If the reading is missing

   Work back from the laboratory to find the last confirmed event.

   * If the buoy recorded a submission but shore recorded no distinct
     reading, check the surface route, destination address and UDP port.
   * If the buoy accepted the reading but never submitted it, examine
     its queue and the times at which it was allowed to send. A reading
     can expire while the buoy waits.
   * If the buoy accepted nothing, check acoustic reception and the
     gateway's input address and port.

The counters ``accepted`` and ``submitted`` locate the stage at which
a reading disappeared. For readings the buoy did submit, ``queueWait``
tells us how long they waited. :doc:`Chapter 37 <ch-observations>`
shows how to follow a particular observation across several hops even
when a gateway changes the protocol carrying it.

How old is the reading on the display?
---------------------------------------

The laboratory asks for every reading to arrive within one minute
of sampling. An operator watching the display asks for the temperature
shown there to be less than a minute old. Can a network satisfy the
laboratory and still disappoint the operator?

Suppose the instrument samples once a minute and every reading takes
10 s to reach shore. The first sample is taken at **4 s**, reaches
the buoy at **6 s** and appears on the display at **14 s**. Its
delivery delay is 14 − 4 = 10 s.

At **17 s** a duplicate arrives. It carries the same sampling time,
so the most recent information available to the operator is already
17 − 4 = 13 s old. By **19 s** its age has risen to 15 s, although
the original delivery delay remains 10 s.

.. figure:: maritime/delay-vs-aoi.svg
   :width: 100%
   :align: center
   :alt: Timeline of a seabed sample created at 4 s, arriving at shore at 14 s with 10 s delivery delay, duplicated at 17 s with AoI 13 s, and queried at 19 s with AoI 15 s.

   Start the delay clock at 4 s and stop it at the first receipt.
   At 17 s the second copy still carries the original timestamp.
   The displayed reading has aged another three seconds since the
   first copy arrived.

The **age of information** is the time elapsed since the newest
sample available at the receiver was taken. A new copy of an old
sample cannot make the display fresher.

At **64 s** the instrument samples again. The display still shows
the sample taken at 4 s, which is now a minute old. The new reading
arrives at **74 s** and the displayed age drops from almost 70 s to
10 s. Every reading meets the delivery deadline, yet the display
is too old for ten seconds in every minute.

With periodic sampling and a fixed delay, the age just before each
update approaches the sampling interval plus the delay. A shorter
sampling interval could therefore help the operator, provided the
network can carry the extra readings. In :doc:`Chapter 43 <freshness>`
we will see how to measure freshness when updates arrive irregularly.

Return to the missing sample
-----------------------------

What happens when the instrument produces readings faster than the
buoy can forward them? Return to the three samples taken at 1, 4 and
7 s in :doc:`Chapter 1 <network-at-sea>`. In this experiment the
two-second age limit applies at the buoy. A reading must leave the
queue before it reaches that age.

Tutorial Step 2 uses the 25 m path from Step 1, with the same bit
rate and preamble. The application now sends 10 bytes of temperature
data and a 23-byte observation header in place of the original
48 bytes. How much earlier does the first packet reach the buoy?

The frame is 15 bytes shorter, saving 15 × 8 / 10,000 = 0.012 s.
The first reading therefore reaches the buoy at about **1.1935 s**
and leaves immediately. Two clocks determine the fate of the next
reading.

* **The buoy's service interval** starts at the first submission.
  With five seconds between submissions, the buoy can next send at
  1.1935 + 5 = **6.1935 s**.
* **The second reading's lifetime** starts when the instrument samples
  at 4 s. With a two-second age limit, the reading expires at
  4 + 2 = **6 s**, even though it reaches the buoy at 4.1935 s.

The reading misses its opportunity by **193.5 ms**. Would doubling
the underwater bit rate save it? Even if the bits took no time to
send, the preamble and propagation would still put the first submission
after 1 s. The next opportunity would still fall after 6 s.

Can we save all three readings?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Try reducing the interval by 200 ms, just enough to recover the
193.5 ms we lost. Keep the two-second age limit. Before running the
experiment, predict the fate of the **third** reading as well as the
second.

With a 4.8 s interval the buoy can submit the second reading at
1.1935 + 4.8 = **5.9935 s**, just before its deadline. That submission
starts a new interval. The next opportunity comes at 10.7935 s, but
the third reading expires at 9 s. We have changed *which* reading
expires without changing the number delivered.

Now set the interval to 3 s, the time between samples. The second
reading can leave as soon as it arrives at 4.1935 s, and the third
can leave at 7.1935 s. The interval between submissions now ends
just as the next reading arrives, so waiting time no longer accumulates.

Run the three cases from the same shell, which should still be in
``examples/maritimegateway``. The first command returns to the
:doc:`Step 2 tutorial </tutorials/maritime/doc/index>`. Compare the
application counters with the arrival times at shore.

.. code-block:: bash

   cd ../../tutorials/maritime
   for gap in 5 4.8 3; do
       echo "Service interval ${gap} s"
       ardora --release -u Cmdenv -c Step2 -r 0 --cmdenv-express-mode=false \
           --result-dir="$results/gap$gap" "--*.buoy.app[0].serviceInterval=${gap}s" \
           '--*.buoy.app[0].maxRecordAge=2s' >"$results/gap$gap.log" 2>&1 || break
       grep -E 'expiredInQueue |unique ' "$results/gap$gap"/*.sca
       grep -E '^\*\* Event.*observation .*shore\.app\[0\]' "$results/gap$gap.log"
   done

With both 5 s and 4.8 s between submissions, the counters read
``expiredInQueue = 1`` and ``unique = 2``. Look at the time of the
second delivery. With 5 s spacing it occurs at about **7.1945 s**,
just after the third sample was taken. With 4.8 s spacing it occurs
at **5.9945 s**, before the third sample even exists. At 3 s spacing
the laboratory receives all three readings.

This is why we began by asking where the missing reading was last
seen. The counters located the loss at the buoy, the timestamps
explained it and the final run tested a remedy. In a network with
more senders or variable delays, use the identity of each reading
to match events across stations.

Choosing the next experiment
-----------------------------

The timing calculations assumed that each frame arrived intact.
To investigate when a receiver can decode a signal, continue with
:doc:`Chapter 5 <reception>`. For the underwater route, turn to
:doc:`Chapter 13 <water-column>` to examine how conditions along
the path affect sound propagation.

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

Suppose you see a line from the buoy to the coast station in Qtenv.
Can you count a delivery? First check what the selected overlay draws.
A line marking a radio transmission can appear even if the receiver
fails to decode the frame. An overlay that marks completed application
transfers answers a different question. Compare the display with the
receiving application's log before counting deliveries.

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

In the bay we could account for every reading because the buoy
received all three. Suppose instead that the instrument sent three
frames and the buoy accepted only two. How could we tell whether the
receiver detected the third signal but failed to recover the data?
In :doc:`Chapter 5 <reception>` we will keep the path length fixed
and change what reaches the antenna.
