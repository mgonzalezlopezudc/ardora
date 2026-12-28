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

We can answer that question by timing a single acoustic transmission.
Then we will follow a reading all the way to shore, where the delay
also depends on what the sensor has to learn before it can transmit
and how long the buoy holds the reading before forwarding it.

.. _how-long-did-delivery-take-and-how-old-is-the-reading:

Where does a packet spend its time?
-----------------------------------

Start the clock when a packet enters the sender's queue and stop it
when the last bit arrives at the receiver. For a single successful
transmission with negligible processing time, the delay is

.. math::

   T_{\text{total}} = T_{\text{wait}} + T_{\text{tx}} + T_{\text{prop}}.

The packet first **waits** for its turn in the queue and for access
to the channel. Once the transmitter starts, it takes time to put
the entire frame on the channel. This **transmission time** is
:math:`T_{\text{tx}} = T_{\text{preamble}} + L/R` for a fixed preamble
followed by :math:`L` bits sent at :math:`R` bits per second.

By the time the transmitter finishes, the first part of the frame
may already have reached the receiver. What remains is the journey
of the last bit. Its **propagation time** is :math:`T_{\text{prop}} = d/c`
for a path of length :math:`d` and constant signal speed :math:`c`.
This is why we add the travel time only once, however long the frame.

A gateway that waits for the entire frame starts the next hop only
after the first one finishes. For such a path, add the delays of the
individual hops and any processing time between them.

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

For this frame the faster modem wins. It saves **44.4 ms**, whereas
moving the buoy saves **6.7 ms**. All three packets arrived in each
run, so each mean describes the same set of packets. If a counter is
zero, the mean delay is undefined. Check reception first. The
:doc:`tutorial </tutorials/maritime/doc/index>` extends the path to 3 km
so you can test that case with different sensitivities.

.. admonition:: At what distance would you change your answer?

   Suppose you can shorten a path by 100 m without changing the modem.
   At 1,500 m/s you save 66.7 ms. That now beats the same rate increase.
   The break-even reduction is 1,500 × 0.0444 = **66.6 m**. This assumes
   the same 111-byte frame can be decoded at either rate on both paths.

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

Suppose the laboratory must display a reading less than one minute
old. Even if every packet arrives within a minute of sampling, can
the display still fall behind? To answer that question, follow one
sample in a separate experiment. Assume the display always keeps
the sample with the latest creation time.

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

The time elapsed since the newest available sample was taken is the
**age of information**. Immediately after the first delivery its age
equals the delivery delay. From then on the age increases by one second
every second until a newer sample arrives. A duplicate leaves it
unchanged at the instant of reception.

If the display still shows the sample taken at 4 s when the clock
reaches 64 s, the reading is a minute old. It fails the display's
freshness requirement even though the first copy took only 10 s to
arrive. In :doc:`Chapter 43 <freshness>` we will measure how long a
display stays useful over a full watch at a shore station.

Return to the missing sample
-----------------------------

In :doc:`Chapter 1 <network-at-sea>` a reading expired just before the buoy could
send it. The network in tutorial Step 2 uses the 25 m path from Step 1.
A 23-byte observation header and 10 bytes of text replace the 48-byte
payload. How much earlier does the first packet reach the buoy?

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

Instead, keep the age limit at 2 s and reduce the service interval to
3 s in :doc:`Step 2 </tutorials/maritime/doc/index>`. The next opportunity
now falls at 4.1935 s, just as the second reading arrives. The third
can leave at 7.1935 s. Check both ends of the path. The buoy should
report ``expiredInQueue = 0`` and the laboratory ``unique = 3``.

Choosing a second experiment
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
