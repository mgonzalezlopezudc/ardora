Four places at sea
==================

At Monterey Canyon the modem hears a packet and the camera does nothing. At
Axial Seamount a reading can reach a satellite and still miss its trip to
shore. What would you count as a delivery?

Choose a place and pause at the first reception. Name the application that
needs the message. Keep watching until it can act, or until its opportunity
passes.

Download the :download:`illustrated guide (PDF, 25 MB) <../Four-places-at-sea.pdf>`
to follow the exchanges offline. Print pages 3–6 for one comparison per
place, or use the event index on page 2 to jump to any of the 20 Qtenv
captures.

.. list-table::
   :widths: 50 50
   :class: borderless

   * - .. image:: canyon.jpg
          :alt: Two moorings and a relay on the slope of Monterey Canyon.

       :doc:`canyon`

       Can the camera start before the sediment arrives?

     - .. image:: gate.jpg
          :alt: A ship passing the Golden Gate and two ferries in San Francisco Bay.

       :doc:`gate`

       Which message tells the crew where the ferries are?

   * - .. image:: reef.jpg
          :alt: A lagoon sensor reaches Heron Island through the surviving relay.

       :doc:`reef`

       Why does the first relay to hear the sensor stay quiet?

     - .. image:: axial.jpg
          :alt: A seafloor reading from Axial Seamount travels through a buoy and a satellite.

       :doc:`axial`

       How can a satellite transfer take 32 seconds longer and still arrive on time?

.. toctree::
   :hidden:

   canyon
   gate
   reef
   axial

The :download:`interactive replay <../replay.html>` works offline.
Choose a place and a run, press **Play**, then select an event to pause.
Tap either seafloor map to inspect depth. The videos use the replay and
slow down at exchanges. Read the simulation clock to measure a delay.

The maps and historical samples come from public surveys and instruments.
The communications are simulated. See the :download:`data notes <../data/README.md>`
for the original records and the choices behind each scenario.
The maps are unsuitable for navigation. Bay and reef imagery contains
modified Copernicus Sentinel data from 2025 and 2026 respectively.
Seafloor relief comes from USGS, CSUMB and MBARI for the canyon and
GMRT Synthesis (CC BY 4.0) for the volcano.

.. _field-qtenv:

How to read a Qtenv capture
---------------------------

The screenshots show the running simulator. Each one pauses **before**
the numbered event. Select the image to enlarge it. Use the running
Qtenv view to locate the stations. The static NED preview shows the
network before Qtenv applies the canyon deployment and projects the
reef stations onto the lagoon.

#. With the :doc:`release build </install>` ready, run ``source ./setenv``
   at the ARDORA root and change to ``showcases/field``. Launch the
   configuration given on the page for your chosen place. ARDORA loads
   the maps from ``images/maps/field`` at the project root. Golden Gate
   loads its satellite image from the local ``data`` folder with ``-i data``.
#. In the lower log pane select **Message/Packet Traffic**. Press
   **Ctrl+F5** for **Run Until**, choose **Fast (rare updates)** and enter
   the event number. Use the same configuration and run number throughout
   a sequence of stops.
#. Check **Next** and the receiving module at the top. Click the **+0s**
   marker on the timeline and expand the named field in the left inspector.
   If several events share a time, match the message name and module.
#. Read **Sender Event#** in the lower pane. Several rows can come from
   one transmission because the medium sends copies to multiple radios.
   Follow the copy addressed to the receiver and check the application
   event or counter before counting a delivery.

The :download:`capture index <qtenv/events.csv>` gives all 20 stops with
their exact times, message types and modules. They come from run 0 of
ARDORA with OMNeT++ 6.5.0 and INET 4.8.0. If event numbers change
after a model update, locate the message by time and receiving module.

Reproduce the comparisons
-------------------------

From the ARDORA root, run all twelve configurations in Cmdenv and compare
their measurements with the saved replay.

.. code-block:: bash

   source ./setenv
   python3 showcases/field/replay.py --check

Add ``--results /path/to/new-directory`` to keep the logs, scalars,
vectors and recorder files. The check verifies the input geometry,
packet paths, comparisons and embedded data. It checks the mooring
positions on the canyon map and the projection of the reef stations.
Refreshing the canvas cannot change the simulated station positions.
Running without ``--check`` replaces the replay data. The screenshots
and videos are separate recordings of the documented runs.
