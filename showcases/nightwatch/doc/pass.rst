Last Light
==========

A ship has one second left on its satellite schedule. Sending a salinity
reading takes just 21 milliseconds once the uplink starts. Is there time?

.. container:: night-watch pass

   :download:`Download Night Watch <../night-watch.html>` to replay all
   three experiments offline. Select **Last Light**.

   .. raw:: html
      :file: embed.inc

What travels in the first pulse?
--------------------------------

Choose **Start at 64 s**, select **Access** and press **Play**. The first
pulse asks for airtime. The reading stays aboard. Jump to **Data uplink**
to see it leave. Guided playback slows down the pulses, so use the
simulation clock to measure the wait between them.

Both runs use the satellite service of the VHF Data Exchange System
(VDE-SAT). At 62.392 s the ship acquires a bulletin describing the
schedule. The only change between runs is when the source generates its
reading. Follow the early reading from the source through the gateway
to the ship's medium access controller, :ned:`VdeSatMac`.

#. At **76.800 s** the ship requests resources on the random access
   channel (RAC).
#. At **81.992 s** the ship decodes a grant on the satellite
   control channel (ASC). The grant tells the ship when it may send.
#. At **94.400 s** the ship transmits on the data channel (DC).
   The satellite application receives the reading at **94.421 s**.

The ship waited **30.4 seconds** from generation to transmission.
The 21 milliseconds in the opening question cover only the last step.

.. figure:: qtenv/early-2203.png
   :width: 100%
   :alt: Qtenv shows RAC, ASC and DC in order in the ship's traffic pane. The satellite radio is about to receive the DC signal.

   **LastLightEarly, before event #2203.** Read the last three rows of
   the ship's traffic pane from top to bottom. The red paths show where
   the signal propagates. To identify the receiving radio for this event,
   read the **In** field at the top.

What runs out at 120 seconds?
-----------------------------

Switch to **Start at 119 s** and select **Access**. The signal reaches
the satellite radio at 119.069 s. At 119.194 s the satellite finishes
decoding the request. That leaves 0.806 s on the schedule.

The satellite schedules grants in the next group of slots, called a
subframe. Here the next grant slot falls after the bulletin expires.
At 120 s the ship clears the pending request. Even though the satellite
is still overhead, the ship has no allocation for the reading.

.. figure:: qtenv/late-2683.png
   :width: 100%
   :alt: Qtenv shows a RAC followed by a service outcome. The result field reads VDE_INTERRUPTED.

   **LastLightLate, before event #2683.** The RAC at 119.067 s is
   followed by a service outcome at 120 s. Inspect its **result** on
   the left. The gateway is about to learn that the transfer was
   interrupted. No grant or data packet appears between these rows.

When does shore get the reading?
---------------------------------

Return to **Start at 64 s** and select **Relay**. A fixed two-second
path carries the reading from the satellite to the ground network.
At 96.421 s the ground relay accepts a *bundle*, a message it can
store until a link opens. Two different clocks now matter.

* At **101.192 s** a second ASC message acknowledges the satellite
  transfer. The gateway records success while the bundle is still waiting.
* At **110 s** the relay's scheduled contact with shore opens.
  The shore application receives the bundle at **110.001 s**, almost
  nine seconds after the gateway recorded success.

.. figure:: qtenv/early-2621.png
   :width: 100%
   :alt: Qtenv shows the ground relay sending a bundle to shore and the pending delivery addressed to dtn://shore/app.

   **LastLightEarly, before event #2621.** The last two traffic rows
   show the service outcome and the later transmission from
   **groundRelay** to **shore**. The bundle inspector gives the
   destination as ``dtn://shore/app``. Step once to deliver it.

By 160 s shore has received one unique reading in the early run and
none in the late run. This comparison holds the prescribed trajectory
fixed. To study how visibility limits a transfer, try
:doc:`../../vdes/satellite/doc/index`.

Reproduce the stops in Qtenv
-----------------------------

With the :doc:`release build </install>` ready, start at the ARDORA root.

.. code-block:: sh

   source ./setenv
   cd showcases/nightwatch/pass
   python3 trace.py --check
   ardora --release -u Qtenv -c LastLightEarly -r 0 -Xev=2203

The last command stops **before** event #2203. Use **Message/Packet
Traffic** for ``ship[0].satMac`` to see the exchange. Select the next
message in the timeline to inspect its fields. Use **Run Until** with
event #2621 and view traffic for the whole network to follow the bundle.
For the interruption, launch again with ``-c LastLightLate -r 0 -Xev=2683``.

The checker compares both runs with the :download:`event trace <../pass/trace.json>`.
The captures use run 0 and seed set 0. The traffic pane lists the
**sender's** event number, which can differ from the pending arrival.

Next, see how missing reports change a ship's apparent course in :doc:`turn`.
