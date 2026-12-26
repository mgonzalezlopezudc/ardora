.. _ug:cha:maritime:

Maritime networks
=================

.. image:: ../chapter-art/users-guide/ch-maritime.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed instrument sends a reading by sound to a buoy. The buoy forwards it by radio to a station across the bay.

The buoy has two ways to send the temperature reading to shore. One uses
radio. The other gives it an Ethernet cable. You run the experiment twice.
After more than two seconds of waiting, the cable saves less than a
millisecond.

Most of the wait is over before the buoy has anything to send. The seabed
instrument has to ask a question, wait for an answer and only then send the
temperature.

**Follow the first three frames.** Keep the underwater link fixed while you
change the surface link. Measure the delivery delay, then leave the clock
running to see how old the reading gets.

If the sea is new to you, start with :doc:`at-sea`. To build the
network one link at a time, use the
:doc:`seabed-to-shore tutorial </tutorials/maritime/doc/index>`.

Following the ship and the reading
------------------------------------

A coast station learns about a ship from periodic broadcasts. The
ship can be moving while the station still displays the last report.
A sensor on the seabed has a different problem. It can stay in one
place while the only vessel that could collect its data sails out
of range. Choose a part of the network to follow.

* **Above the surface**, :doc:`chart` explains what a ship's reported
  velocity means. Estimate :doc:`how far the coast station can hear
  <horizon>`. Follow a position broadcast in :doc:`ch-ais` and an
  upload competing for the same transmitter in :doc:`ch-vdes`.
* **Below the surface**, start with :doc:`water-column`. Use the
  physics to :doc:`choose a link <ch-acoustic>`, :doc:`share it
  <sharing>`, :doc:`guide a vehicle <ch-underwater>` and
  :doc:`time a relay <relay-timing>`. Then see
  how unfamiliar devices can exchange a :doc:`JANUS alert <ch-janus>`.
* **At the buoy**, learn to :doc:`store data between contacts <ch-bundles>`
  and :doc:`choose a path to shore <ch-observations>`. Finish by
  :doc:`measuring how long the display stays fresh <freshness>`.
* **In port**, :doc:`follow a warning from issue to cancellation
  <maritime-services>`. Then :doc:`compare the models with field data
  <measured-links>` before applying the results elsewhere.

.. toctree::
   :maxdepth: 1
   :hidden:

   reception
   chart
   horizon
   ch-ais
   ch-vdes
   maritime-services
   water-column
   ch-acoustic
   sharing
   ch-underwater
   relay-timing
   ch-janus
   ch-bundles
   ch-observations
   freshness
   measured-links

How long did delivery take, and how old is the reading?
-------------------------------------------------------

For one successful hop with no processing delay, start the clock when the packet enters
the queue and stop it when the last bit arrives. The elapsed time has
three parts.

.. math::

   T_{\text{total}} = T_{\text{wait}} + T_{\text{tx}} + T_{\text{prop}}

* **Waiting** (:math:`T_{\text{wait}}`). How long did the packet spend in
  the queue or waiting for the channel?
* **Transmission**. Sending :math:`L` bits at :math:`R` bits per second
  takes :math:`L/R` seconds. Add any fixed preamble sent separately.
  For the 111-byte tutorial frame at 10 kbit/s this gives
  88.8 + 100 = 188.8 ms.
* **Propagation** (:math:`T_{\text{prop}} = d/c`). How long did each bit
  take to travel distance :math:`d` at speed :math:`c`?

For a gateway that waits for the entire frame, repeat the calculation
for each hop and add any processing time between hops.

.. figure:: maritime/journeys.svg
   :width: 100%
   :alt: A vessel reports its position directly to shore. A sensor reaches a buoy through a relay and uses a separate surface service.

   Count one hop for the position report at the top. Below, the
   relay receives the whole frame before sending a second one.
   The gateway sends a third. If you remove the relay, as we will
   in the first experiment, which waiting times can remain?

An operator looking at the display asks a different question. How long
ago did the sensor take the freshest sample available here? That interval
is the **Age of Information (AoI)** at time :math:`t`.

.. math::

   \Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)

Use the latest **creation time** among the samples received so far
from that source, :math:`t_{\text{gen}}^{\text{latest}}(t)`.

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
   The display has aged another three seconds since the first copy
   arrived.

A sensor, a gateway and a shore station in ARDORA
-------------------------------------------------

The sensor, buoy and shore station each run an application.
:ned:`MarineObservationSource` timestamps a reading. The buoy's
:ned:`MarineObservationGateway` accepts it on one interface and
submits it on another. :ned:`MarineObservationSink` counts distinct
readings at shore. Keep the first hop fixed and change the second.

The :doc:`tutorial </tutorials/maritime/doc/index>` starts with a
25 m link at 10,000 bit/s. Here the buoy is 150 m above
the sensor, the rate is 1,000 bit/s and the sensor must learn the
buoy's link-layer address over the water. Keep these conditions fixed
when comparing the two surface links.

Follow :doc:`/install` to build both libraries and load the OMNeT++, INET
and ARDORA environments. Start in the ARDORA root. For a debug build,
replace ``--release`` with ``--debug``.

.. code-block:: sh

   cd examples/maritimegateway
   ardora --release -u Cmdenv -c AcousticToWired -r 0
   ardora --release -u Cmdenv -c AcousticToRadio -r 0

Why does one reading take three crossings?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Add ``--cmdenv-express-mode=false`` to either command. Look for
``Transmission started:`` at the acoustic radios. The first transmission
is called ``arpREQ``. Where is the temperature reading?

The sensor knows the buoy's IP address. To send a frame it also needs
the address of the buoy's network interface. The **Address Resolution
Protocol (ARP)** lets the sensor broadcast a question and the buoy
reply with that address. The reading waits at the sensor until the
reply comes back. Tutorial Step 1 uses ``GlobalArp``, which looks up the answer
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
   itself. A later reading could reuse a cached address.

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
protocol translations, see :doc:`ch-observations`.

Find a starting configuration
-----------------------------

For a moving vehicle, first decide whose position matters. To control a
survey from uncertain onboard measurements, start with
:ref:`navigation and waypoint arrival <ug:underwater:guidance>`. To study
what vehicles can agree on after exchanging packets, start with
:ref:`cooperative missions <ug:underwater:cooperation>`. The
:doc:`maritime learning map </tutorials/maritime/doc/learning-map>`
compares the underlying channel and networking models.

Choose a row and open its directory from the ARDORA root. Replace
``NAME`` in ``ardora --release -u Qtenv -c NAME -r 0`` with the configuration
in that row. Switch to ``Cmdenv`` for batch runs. Check the iteration
variables before combining runs. Run 1 may change a parameter as well
as the random seed.

.. list-table::
   :header-rows: 1
   :widths: 50 50

   * - Question
     - Directory and configuration
   * - Which coastal stations can hear a ship?
     - ``examples/ais``, ``MixedFleet``
   * - Can a ship combine terrestrial and satellite VDE?
     - ``examples/vdes``, ``IntegratedVdes``
   * - Which :doc:`VDES radios </showcases/maritime-osg-vdes/doc/index>` heard the frame?
     - ``showcases/maritime-osg-vdes``, ``General``
   * - How much noise does a hydrophone pick up?
     - ``showcases/acoustic``, ``AmbientNoise``
   * - How does a :doc:`dive look in 3D </showcases/maritime-osg-underwater/doc/index>`?
     - ``showcases/maritime-osg-underwater``, ``Dive``
   * - When can two seabed sensors transmit without interfering?
     - ``showcases/acousticnetwork``, ``Csma``
   * - What future window does a JANUS receiver reserve?
     - ``examples/janus``, ``SingleRepeat``
   * - Does a relay have a valid depth estimate?
     - ``showcases/underwaterranging``, ``DbrLive``
   * - Will a future contact open before expiry?
     - ``showcases/dtncollection``, ``CollectionScheduledLate``
   * - Which link delivers the freshest reading?
     - ``showcases/maritimegatewayvde/adaptive``, ``ShoreSat``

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

Go back to the first experiment. The buoy detects the start of a frame.
Which event would prove it had the entire reading? Check :doc:`what reached
the receiver <reception>` before you start debugging the gateway.
