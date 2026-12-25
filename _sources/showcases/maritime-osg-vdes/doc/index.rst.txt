Three ships at North Light
==========================

**Aurora**, **Meridian** and **Vega** pass the lighthouse at
**North Light**. Three radios can hear a berth plan addressed
to one vessel. How many applications should receive it?

Use the five filtered 3D views of the same two minutes of VHF
Data Exchange System (VDES) traffic. Start with a broadcast,
then compare the addressed message. Follow the receiver at each
ship before following the application that acts on the plan.

A VHF signal travels about 3 km in 10 µs. At this scale more of
the exchange is visible in the scheduling of bursts than in the
motion of a wavefront. Use the lights to locate the transmitters
and the event log to time individual receptions.

A berth plan tells a ship where to moor. In :ned:`VdesRoadstead` the shore
station addresses it to Meridian. :ned:`VdeTerMac` handles the terrestrial
transfer and :ned:`VdesOsgVisualizer` shows where the radio signals travel.
Look for the plan’s identifier in the receiving application on Meridian.
Compare that one receipt with the three application deliveries of Vega’s
broadcast.

.. figure:: media/roadstead.png
   :width: 100%
   :alt: At sunset three ships cross a coastal harbor. Cyan, gold and violet radio paths connect the ships and the lighthouse.

   **General** at 60.8 s in Qtenv. The cumulative HUD shows 13 AIS, one ASM,
   and 49 terrestrial VDE transmissions so far, while glowing arcs highlight
   the most recent radio receptions.

Entering the harbor
-------------------

This showcase requires OMNeT++ with Qtenv, OpenSceneGraph (OSG), and an OpenGL
compatibility context supporting GLSL 1.20. Follow the :doc:`release build
instructions </install>` with INET's ``VisualizationOsg`` feature enabled.
From the ARDORA root in the same shell, open the harbor.

.. code-block:: shell

   cd showcases/maritime-osg-vdes
   ardora --release -u Qtenv -c General -r 0

Open the **3D scene** tab in the network inspector, press **Run**, and pause
near 61 s. Drag to orbit and scroll to zoom; widening the inspector window
gives the ships room to pass cleanly. Replace ``General`` after ``-c`` to
switch among the other camera and service views.

Reading the lights
------------------

Each visual primitive maps to a specific physical-layer event rather than an
application-layer guarantee:

* A **ring** expands around a transmitter when its radio starts a frame,
  tracking the moving vessel. The transmission counter increments once per
  frame, regardless of how many stations receive it.
* A **directed arc** with a midpoint arrowhead appears when a receiver
  completes a frame. Follow the moving highlight to that station.
  VDE-TER data arcs are higher and brighter than the arcs for bulletins,
  grants and acknowledgments. The intended receiver lights up at full
  brightness. Radios that overhear the burst appear dimmer. Coral red
  marks a bit error.
* A **live packet ticker** above the lower-left service counters logs the most
  recent timestamped transmissions and addressed receptions (or ``[ERR]``
  events). Visual markers persist for four simulated seconds and stay anchored
  to moving ships; arc height, brightness, and animation speed are purely
  visual—they do not encode range, received power, or latency.

.. list-table::
   :header-rows: 1
   :widths: 23 32 45

   * - View
     - Radio activity
     - What to look for
   * - **Positions**
     - Cyan · AIS
     - Routine ship reports and shore transmissions
   * - **Broadcast**
     - Gold · ASM
     - One application-specific message from Vega
   * - **Duplex**
     - Violet · VDE-TER
     - Control traffic and two addressed transfers
   * - **Bridge**
     - All three services
     - A moving viewpoint centered on Aurora

**General** displays all three VDES services from a fixed harbor viewpoint. In
the single-service views, notice that the greyed-out counters still advance—the
filter hides visual arcs without silencing the underlying radios.

One broadcast, three deliveries
-------------------------------

Run **Broadcast**. Vega's application requests to transmit ``PILOT ABOARD`` at
12 s, yet if you pause just before 60 s the ASM counter still reads zero.
Submitting a message to the link layer delegates transmission timing to the MAC
scheduler; in this run, Vega's radio finally gains channel access at 60.480 s.
Advance to 61 s and count the gold arcs radiating outward.

.. figure:: media/broadcast.png
   :width: 100%
   :alt: A gold ring surrounds Vega. Three gold arcs lead to Aurora, Meridian and North Light.

   The gold counter reads one while three arcs connect Vega to Aurora,
   Meridian, and North Light. Each receiving ASM application delivers Message 2
   at about 60.506 s—confirming that a single transmission yielded three
   distinct application deliveries.

Next, run **Positions** and pause near 72 s. Locate an active cyan ring around
Aurora or Meridian and compare the few currently visible paths against the
higher cumulative AIS count, which tallies earlier frames whose four-second
visual arcs have already faded.

.. figure:: media/ais.png
   :width: 100%
   :alt: Cyan AIS paths link the fleet to North Light and to neighboring ships.

   **Positions** at 71.8 s. Ships transmit Class A AIS position reports
   independently of ASM while the other two services remain active in the
   background.

Who received the berth plan?
----------------------------

Switch to **Bridge** to ride along with Aurora's wake and watch the violet
VDE-TER traffic after 35 s. Aurora submits an 8,000-byte voyage report upload
to shore: North Light assembles the complete segment at 46.773 s, and Aurora
learns that its request succeeded at 47.893 s—two separate events on opposite
ends of the link.

.. figure:: media/aurora.png
   :width: 100%
   :alt: Close view of Aurora, its wake and the violet transmission ring, with North Light across the harbor.

   **Bridge** during Aurora's upload. A multi-kilobyte transfer requires
   multiple radio bursts, and accompanying signaling frames also increment the
   violet transmission counter.

Finally, open **Duplex** and run to 89 s. At 82 s, North Light submitted a
7,400-byte berth plan addressed specifically to Meridian (station 244001002).
Follow the high, bright violet arc from North Light to Meridian. The
lower-left display names the receiver. Fainter arcs reach Aurora and Vega
because their radios hear the same bursts. Neither application gets the berth
plan.

.. figure:: media/downlink.png
   :width: 100%
   :alt: Violet arcs reach several vessels during an addressed transfer from shore.

   North Light transmits as station ID 244000001. Check the receive log of
   ``ship[1].terApp`` at 89.813 s for that ID; the shore application records
   transfer completion later at 91.093 s.

Checking the evidence
---------------------

From ``showcases/maritime-osg-vdes``, run the automated invariance check:

.. code-block:: shell

   python3 check.py

The script executes **Reference** without the 3D observer and then all five
views with Cmdenv's simulated GUI refresh active, confirming that transmission
starts, requests, local completions, and application deliveries match in exact
order and timestamp. In run 0 with seed set 1, count 37 AIS, one ASM and 93
VDE-TER transmissions. At the applications look for **five deliveries**. One
ASM broadcast accounts for three copies, and two VDE-TER segments account for
the rest. Each station’s ``reporting`` module counts AIS reports separately.

The lighthouse, ships, harbor buildings, turbines, and wakes are generated
procedurally and enlarged by a factor of 1.7 for readability, while radio
propagation always uses true station coordinates. This scene focuses on
terrestrial VDES services—for beyond-the-horizon links, see the
:doc:`satellite study <../../vdes/satellite/doc/index>`, and to experience a
much slower acoustic wavefront, visit the
:doc:`underwater survey <../../maritime-osg-underwater/doc/index>`.

For scene parameters, see :ned:`VdesOsgVisualizer`. The :doc:`developer walkthrough
</doc/src/developers-guide/ch-maritime-visualization>` traces a frame all the way from
the radio signal to the OpenSceneGraph scene graph.
