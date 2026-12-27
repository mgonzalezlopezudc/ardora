Autonomous Underwater Observatory II
===========================================

A collector returns with an hour-old reading of 16 °C. It tells the shore
team that a warm front passed the station. Should the team also paint that
part of the map warm **now**? This distinction explains why a policy that
detects more events can produce a less accurate map.

.. figure:: flow.svg
   :width: 100%
   :alt: Four arrays send readings by vehicle to two buoys. The vehicles share one berth. Shore can receive by radio or satellite.

   Each vehicle returns before it offloads. A collector waiting for its
   turn to charge has already handed its reports to a buoy.

Follow the first collection
---------------------------

.. figure:: sortie.png
   :width: 100%
   :alt: Fusion Qtenv view of four vehicles and their individual seabed arrays.

   The 128-instrument demonstration groups 32 separate batteries and
   queues under each array icon. The lines show messages.

.. video:: sortie.mp4
   :width: 100%
   :align: center

At 1,800 s the dock assigns a sector to each autonomous underwater vehicle
(AUV). Current slows the outward journey. Watch the range request and
echo between an AUV and its transponder. The vehicle uses half the round
trip time and a sound speed of 1,500 m/s to estimate the remaining distance.
It knows which side of the transponder it approached from. Without that
assumption a single range would leave two possible positions.

Follow a report through an outage
---------------------------------

.. figure:: satellite.png
   :width: 100%
   :alt: Qtenv buoy counters separate VHF radio and satellite deliveries on day 13.

   The buoy counters show admissions to each service. Only the shore
   module decides whether a received report triggers a new warning.

.. video:: satellite.mp4
   :width: 100%
   :align: center

On day 13 both very high frequency (VHF) links are down. The first buoy
passes a batch to its peer. When that buoy also finds its radio unavailable,
it selects satellite service. A batch of 32 records takes at least 126 s
over satellite, including 30 s of fixed delay. A busy link adds queueing.
The simulation models batch service times and does not transmit a separate
radio packet per reading.

Compare thirty days
-------------------

:download:`Download the interactive comparison <results.html>` and open it
locally in a browser. Start with 512 instruments. Switch from **Events
detected** to **Depleted instruments**, then **Temperature RMSE**. Root
mean square error (RMSE) measures the typical size of the map errors in °C,
giving larger errors more weight.

* **Periodic** samples every three hours. An hour-long event can fall
  entirely between readings.
* **Adaptive** checks every 20 minutes and queues additional reports when
  a reading crosses 15 °C in either direction. Monitoring consumes energy
  even when there is nothing new to report.
* **Resilient** keeps that sampling rule, reassigns work while one AUV is
  unavailable and enables buoy and satellite failover.

Across eight matched seeds at 512 instruments, the three policies detected
39.6%, 92.5% and 95.8% of events. Resilient finished all 960 tasks, yet
the mean map error rose from 1.083 °C with Adaptive to 1.116 °C. Shore
keeps the newest delivered reading until a newer observation arrives.
An old warm reading can outlast the front. The study measures the net
effect of recovery and does not isolate a single explanation for that rise.

Run the comparison again
------------------------

From the built ARDORA checkout, choose a new output directory.

.. code-block:: sh

   source ./setenv
   python3 showcases/observatoryfleet/check.py --mode release --study --output /tmp/fleet
   python3 showcases/observatoryfleet/dashboard.py /tmp/fleet/trials.csv /tmp/fleet/results.html

Compare the paired differences in ``differences.csv``. The six additional
controls in ``controls.csv`` isolate failures such as losing the transponder
or reducing dock power. For packet-level observations, return to
:doc:`the smaller observatory <../../autonomousobservatory/doc/index>`.
