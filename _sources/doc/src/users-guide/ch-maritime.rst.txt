.. _ug:cha:maritime:

Maritime networks
=================

.. image:: ../../../images/brand/ARDORA-emblem.svg
   :align: right
   :width: 128px
   :alt: ARDORA

A ship broadcasts its position on schedule, yet the coast station still
shows its old position. Where would you look first? Check whether the ship
sent the report, whether the station decoded it and whether the tracking
application updated the display. Each event answers a different question.

Now follow a temperature reading from the seabed. The buoy can receive
the reading immediately after the acoustic transmission reaches it and
still wait minutes for a satellite pass. If you want to know what an
operator ashore can see, follow the reading all the way to shore and
keep the time when the sensor took the sample.

.. figure:: maritime/journeys.svg
   :width: 100%
   :alt: A vessel reports its position directly to shore. A sensor reaches a buoy through a relay and uses a separate surface service.

   Two archetypal journeys through ARDORA's maritime models. Follow the upper
   path to study direct surface radio reporting (AIS and VDES). Follow the
   lower path to study a seabed measurement that crosses acoustic relays,
   buffer storage at a surface gateway, and a separate backhaul link to shore.

**How the User’s Guide is organized.** This overview chapter introduces the
two main maritime packet journeys, runs a minimal two-case gateway comparison
to show how to read event logs, maps research questions to starter
configurations, and defines delivery delay versus Age of Information (AoI).
The seven chapters that follow form three natural reading tracks:

* **Surface radio:** :doc:`ch-ais` → :doc:`ch-vdes`
* **Underwater links and autonomy:** :doc:`ch-acoustic` → :doc:`ch-underwater` → :doc:`ch-janus`
* **End-to-end storage and shore gateways:** :doc:`ch-bundles` → :doc:`ch-observations`

.. tip::

   For a first experiment, try the two runs below. To build the network
   one link at a time, follow the
   :doc:`seabed-to-shore tutorial </tutorials/maritime/doc/index>`.
   You can also :doc:`experiment with distance and signal loss </tutorials/maritime/doc/explorer>`
   in your browser.

Which part of the journey are you studying?
-------------------------------------------

.. figure:: maritime/maritime-stack-layers.svg
   :width: 100%
   :align: center

   Four-layer ARDORA maritime protocol stack spanning physical channels and
   ocean-current mobility, acoustic/VDES/JANUS MACs, multi-hop routing and
   BPv7 DTN gateways, and 3D OpenSceneGraph visualization.

Start with the event you want to measure.

.. toctree::
   :maxdepth: 1

   ch-ais
   ch-vdes
   ch-acoustic
   ch-underwater
   ch-janus
   ch-bundles
   ch-observations

* **Did the coast station hear the ship?** Use :doc:`ch-ais` to trace a
  position report from its time slot to the vessel track. See
  :doc:`ch-vdes` when the ship also sends data to shore or a satellite.
* **Can the buoy decode the signal?** Use :doc:`ch-acoustic` to estimate
  travel time and received power for sound or light. See :doc:`ch-janus`
  for acoustic signalling between devices that share a channel.
* **Which vehicle should relay the reading?** In :doc:`ch-underwater`,
  compare a vehicle's true position with the estimate it uses to forward
  packets, then see how motion and channel access affect delivery.
* **What if the link to shore is closed?** Use :doc:`ch-bundles` to
  schedule transfers across gaps in connectivity. Use :doc:`ch-observations`
  to count distinct readings and measure their age at shore.

Run a first experiment
----------------------

If you replace the buoy's Ethernet cable with a radio, how much later
will the reading reach shore? Both runs use the same acoustic link from
the seabed. Only the link from the buoy to shore changes.

.. figure:: maritime/first-experiment-scenario.svg
   :width: 100%
   :align: center
   :alt: Three-node comparison scenario showing sensor.app[0] sending at 1.000 s over 150 m of water to buoy.app[0] at 3.384 s, then reaching shore.app[0] via Ethernet (+0.019 ms) or radio (+0.893 ms).

   Scenario for the first controlled experiment in ``examples/maritimegateway``.
   Keeping the 150 m underwater leg identical isolates the buoy-to-shore link
   difference (+0.874 ms for surface radio over Ethernet).

Follow :doc:`/install` to build both libraries and load the OMNeT++, INET
and ARDORA environments. Start in the ARDORA root. For a debug build,
replace ``--release`` with ``--debug``.

.. code-block:: sh

   cd examples/maritimegateway
   ardora --release -u Cmdenv -c AcousticToWired -r 0
   ardora --release -u Cmdenv -c AcousticToRadio -r 0

Before comparing the runs, predict which events should occur at the
same time. Both sensors send at **1 s**. Sound takes 100 ms to travel
150 m at 1,500 m/s, but the buoy needs the complete frame before it
can forward the reading.

To follow the packet, add ``--cmdenv-express-mode=false`` to each command
and look for events at ``sensor.app[0]``, ``buoy.app[0]`` and ``shore.app[0]``.
The event log gives simulation times. Subtract the creation time to get
the delivery delay.

* **At the buoy**, both runs receive and forward the reading at 3.384 s.
  The underwater leg took 3.384 − 1 = **2.384 s**.
* **At shore over Ethernet**, the reading arrives at 3.384019 s.
  The end-to-end delay is **2.384019 s**.
* **At shore over radio**, it arrives at 3.384893 s.
  The end-to-end delay is **2.384893 s**.

Switching to radio added about **0.874 ms**. In each 15 s run the buoy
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

Choose a row and open its directory from the ARDORA root. Replace
``NAME`` in ``ardora --release -u Qtenv -c NAME -r 0`` with the configuration
in that row. Switch to ``Cmdenv`` for batch runs. Check the iteration
variables before combining runs. Run 1 may change a parameter as well
as the random seed.

ARDORA builds the former INET maritime features together. The middle
column helps you recognize their old names. See :doc:`/COMPATIBILITY`
for optional dependencies.

.. list-table::
   :header-rows: 1
   :widths: 31 38 31

   * - Research question
     - Former project feature
     - Directory and configuration
   * - Which coastal stations can hear a ship?
     - ``AisExamples``
     - ``examples/ais``, ``MixedFleet``
   * - Can a ship combine terrestrial and satellite VDE?
     - ``VdesExamples``
     - ``examples/vdes``, ``IntegratedVdes``
   * - Which :doc:`VDES radios </showcases/maritime-osg-vdes/doc/index>` heard the frame?
     - ``MaritimeOsgVdesShowcase``
     - ``showcases/maritime-osg-vdes``, ``General``
   * - How much acoustic power reaches the hydrophone?
     - ``AcousticAnalyticalExamples``
     - ``showcases/acoustic``, ``AmbientNoise``
   * - How does an underwater :doc:`dive look in 3D </showcases/maritime-osg-underwater/doc/index>`?
     - ``MaritimeOsgShowcase``
     - ``showcases/maritime-osg-underwater``, ``Dive``
   * - When can two seabed sensors safely transmit?
     - ``AcousticNetworkingShowcases``
     - ``showcases/acousticnetwork``, ``Csma``
   * - What future window does a JANUS receiver reserve?
     - ``JanusExamples``
     - ``examples/janus``, ``SingleRepeat``
   * - Does an underwater relay have a valid live depth?
     - ``RuntimeRoutingShowcase``
     - ``showcases/underwaterranging``, ``DbrLive``
   * - Will a future DTN contact open before expiry?
     - ``DtnCollectionShowcase``
     - ``showcases/dtncollection``, ``CollectionScheduledLate``
   * - Which surface bearer delivers the freshest reading?
     - ``AdaptiveObservationShowcase``
     - ``showcases/maritimegatewayvde/adaptive``, ``ShoreSat``

How long did delivery take, and how old is the reading?
-------------------------------------------------------

For one successful transmission, start the clock when the packet enters
the queue and stop it when the last bit arrives. The elapsed time has
three parts.

.. math::

   T_{\text{total}} = T_{\text{wait}} + T_{\text{tx}} + T_{\text{prop}}

* **Waiting** (:math:`T_{\text{wait}}`). How long did the packet spend in
  the queue or waiting for the channel?
* **Transmission** (:math:`T_{\text{tx}} = L/R`). How long did it take to
  send a frame of :math:`L` bits at :math:`R` bits per second?
* **Propagation** (:math:`T_{\text{prop}} = d/c`). How long did each bit
  take to travel distance :math:`d` at speed :math:`c`?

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

   Why delivery delay and Age of Information answer different questions. Once
   a sample arrives ashore its delivery delay (10 s) never changes, whereas the
   operator's Age of Information keeps climbing at one second per second—even
   when a duplicate copy arrives at 17 s.

For worked simulation studies and plots, browse the :doc:`maritime showcases
</showcases/maritime/index>`. If you plan to extend ARDORA with a new
maritime radio, MAC protocol, or gateway adapter in C++, start with the
:doc:`maritime developer guide </doc/src/developers-guide/ch-maritime>`.
