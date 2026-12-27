When should an underwater observatory discard a reading?
========================================================

A vehicle returns to its buoy with two temperature surveys. The first
describes calm water. The second catches a warm front. If the vehicle
sends the older survey first, how long will the control centre wait
before it can warn the seabed station?

Try **Survey** and **Fresh** in ``showcases/autonomousobservatory``.
Only the vehicle's queue lifetime changes. With three stations and
regular sampling, keeping records for 35 seconds delivers all six
readings. A 15-second lifetime removes the first three before offload.
The warning reaches the coastal decision point **7.2 seconds earlier**.

From the berth to the front
---------------------------

.. figure:: front.png
   :width: 100%
   :alt: Three seabed stations report a warm front while the survey vehicle holds three earlier readings.

   The numbers above the sensors are local readings. The vehicle's
   counter still shows just the first three records. The positions in
   this diagram identify roles. Physical distances come from mobility.

.. video:: front.mp4
   :width: 100%
   :align: center

Watch the sent counters change from one to two. The front travels at
1 m/s and crosses the first sensor at 18 s, between the two acquisitions.
The water changes from 12 to 16 °C. With a half-second response time,
the first instrument reads 15.99 °C at 21 s. The underwater relay waits
until 24 s before sending the second batch to the vehicle.

The vehicle has already exchanged docking messages, charged at its
berth and left on a survey. Its return at 28.73 s and two successful
clock exchanges are both necessary for the 32 s offload window.
The acoustic link can reach the vehicle anywhere on this short route,
including the berth. Position affects propagation. It does not decide
whether the application accepts an incoming packet.

A warning travels back
-----------------------

.. figure:: warning.png
   :width: 100%
   :alt: The control centre has received four reports and the warning is crossing the wired link to the buoy.

   The fourth arrival is the first warm reading. Follow its source,
   sequence number and acquisition time across the change of transport.

.. video:: warning.mp4
   :width: 100%
   :align: center

The buoy hands observations to a surface vessel's terrestrial VHF data
exchange service (VDE-TER). The base station passes each decoded record
through a wired bridge to shore. At 44.186 s the control centre accepts
a new reading of at least 15 °C, aged less than 45 s. It sends a copy
of that reading on a dedicated warning port. The bridge sends the copy
over a separate cable to the buoy. The buoy transmits it acoustically to
station 0. Several radios can hear the signal, but only the sentinel
listens on the destination port. This is a one-shot warning. It does
not change sensor settings.

Try three failures
------------------

* In **ShortContact**, one second of charge cannot fund the survey.
  The vehicle refuses the mission after clearing the berth. It can
  still hear the six reports, which expire aboard it.
* In **MissedSync**, the vehicle returns but lacks a clock fit.
  Inspect ``returned`` and ``clockReady`` on ``second.app[1]`` to tell
  the two failure modes apart.
* In **Stale**, all six readings reach shore, but none meet the
  two-second warning limit. Delivery alone cannot guarantee action.

To reproduce the videos, use the Fusion style and reset the Qt palette.
Run ``Survey``, run 0, at 1× zoom in a 1366 × 850 display. Advance in
Express to 20.99 s or 44.18 s, then switch to Normal with message names
visible. The second recording joins two consecutive sections of the
same run at the buoy.

Why array size matters
----------------------

Run the paired study from an activated checkout with a new output directory.

.. code-block:: bash

   python3 showcases/autonomousobservatory/check.py --mode release \
       --study --jobs 2 --output /tmp/observatory-study

The experiment varies the start time within each station's slot. Some
neighbouring bursts overlap. Each pair uses the same seed and the same
two readings per station. The table shows the mean fraction of generated
records delivered and the number of runs in which shore issued a warning.

.. list-table::
   :header-rows: 1

   * - Stations
     - Delivery, 35 s
     - Delivery, 15 s
     - Warnings, 35 s
     - Warnings, 15 s
   * - 3
     - 83.3%
     - 41.7%
     - 8/8
     - 8/8
   * - 12
     - 46.9%
     - 44.3%
     - 0/8
     - 8/8
   * - 48
     - 11.6%
     - 12.0%
     - 0/8
     - 8/8

At 48 stations, similar delivery fractions hide a different picture of
the water. The longer queue gives the slow surface service many early
reports to send first. The shorter queue frees that service for warm
readings. Even then, fewer than a quarter of sites contribute a reading
on average. A prompt warning says little about the spatial detail available
to the operator.

.. figure:: priority.svg
   :width: 100%
   :alt: At 48 sites, seed 0, the long queue delivers two warm readings too late. Nine arrive on time with the short queue.

   Each panel shows all 13 shore arrivals. In the 35 s case, the first
   warm reading arrives aged 56.9 s. With the 15 s queue, the first is
   only 16.0 s old. Nine records qualify, but only the first triggers
   the one-shot warning.

Open ``trials.csv`` and compare seed 0 at 48 stations. Follow
``Survey-0-observations.csv`` and ``Fresh-0-observations.csv`` in the two run folders to distinguish missing acoustic
arrivals, expiry aboard the vehicle and losses after offload. These
eight paired schedules describe this route and offered load. Different
front timing or a faster surface service could change the decision.
