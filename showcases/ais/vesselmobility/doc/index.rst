How does vessel motion become an AIS position report?
=====================================================

The ship has stopped. Its bow still points somewhere, but the arrow that
showed where it was going has disappeared. Which direction would you put in
the next position report?

Follow two mobility examples through ARDORA's AIS reporting
application to a fixed shore station. A WGS84 geographic coordinate
system anchored at 52° N, 4.5° E converts local positions in metres
to latitude and longitude. Compare the motion at the instant of
reporting with the values decoded at shore.

.. video:: vesselmobility-packets.mp4
   :width: 100%
   :align: center

``HarborManeuver``, run 0. Compare the spacing of the reports before and
during the turn. The animation skips the intervening reports.

Three directions on a chart
---------------------------

Imagine standing on deck. The direction the bow points is the **heading**. The
direction the ship travels relative to Earth is its **course over ground
(COG)**. The direction you would look to see the coast station is the
**bearing to shore**. A ship cruising past a headland can hold a constant
heading and course while its bearing to shore sweeps continuously.

Along a straight leg at constant speed, predicting the next position is simply
velocity times elapsed time resolved along the course: heading east (course
090°) at 5 m/s advances the vessel roughly 50 m east every 10 s. On a
northbound leg, check the sign of the canvas's vertical axis before
interpreting whether screen :math:`y` increases or decreases.

Even with flawless radio reception, a maneuver breaks straight-line
extrapolation. First compare the decoded report with the motion at *report
generation*. A mismatch here points to the reporting or encoding step. Then
compare that same report with the vessel’s position at *display time*. This
second difference includes the distance travelled since the sample. When
reports are spaced far apart, a smooth turn can look like an abrupt corner on
a shore display.

From a mobility update to an AIS report
---------------------------------------

In :ned:`AisVesselMobilityShowcase` the motion model supplies position,
velocity and orientation to :ned:`AisReporting`. When :ned:`AisMac` schedules
a report, the ship broadcasts a sample of that motion. :ned:`AisShoreStation`
can update its picture only when its radio decodes the burst.

Hover over a vessel during the first 60 seconds, while it listens and shore
still has no report. Qtenv reads the simulated position directly, so you can
already see the vessel moving. Hover again once reporting begins. Compare
the live coordinates with the last reported position and its age. The trail
can show turns between reports that shore missed.

Predict the point of closest approach
-------------------------------------

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 36-49

In ``OpposingTraffic``, the two vessels start at x = 200 m and
x = 1,900 m and close horizontally at
7 + 5 = 12 m/s. Dividing their 1,700 m
initial separation by that closing speed predicts their point of closest
approach at

.. math::

   t_{\text{CPA}} = \frac{1{,}700\;\text{m}}{12\;\text{m/s}} \approx 141.67\;\text{s},

when both ships reach x ≈ 1,192 m. Their lanes are 800 − 420 = 380 m apart
from north to south, regardless of icon size or chart zoom.

Notice also the angular convention shift between mobility parameters and
maritime navigation fields. Planar mobility measures angles counterclockwise
from positive :math:`x` (east), whereas maritime course is measured clockwise
from north: so 0° in the mobility config becomes a 90° (east) course, and
180° becomes a 270° (west) course. To check speed over ground in knots,
convert from meters per second via

.. math::

   v_{\text{kn}} = v_{\text{m/s}} \times \frac{3{,}600}{1{,}852}.

Repeat a waypoint at a later time to make the vessel stop there. With zero
displacement and speed, the velocity vector has no direction, so course over
ground is undefined. You can still see which way the bow points.

Run the scenarios
-----------------

Load the OMNeT++, INET and ARDORA environments and launch either scenario from
``showcases/ais/vesselmobility``:

.. code-block:: sh

   ardora --release -u Qtenv -c OpposingTraffic
   ardora --release -u Qtenv -c HarborManeuver

Qtenv renders maritime vessel icons, trails, velocity arrows, and orientation
indicators. Hover over a vessel during the first 60 s. The tooltip can show
live motion even while the ship is still listening and shore has no report.
After the first broadcast, compare the live position with the last position
decoded at shore. The tooltip gives the report’s age in simulation seconds.
Replace ``Qtenv`` with ``Cmdenv`` for headless runs and check the
``reportsReceived:count`` scalar at ``shore.reporting``.

Opposing traffic
----------------

A Class A vessel steams east at 7 m/s while a Class B SO vessel steams west at
5 m/s, both driven by `LinearMobility <https://inet.omnetpp.org/docs/4.8/api/types/inet.mobility.single.LinearMobility.html>`__ along parallel lanes 380 m apart.
They pass each other about 142 seconds into the run.

.. figure:: figures/qtenv-opposing-traffic.png
   :width: 100%
   :alt: Qtenv view of OpposingTraffic shortly after the two vessels pass on parallel east-west lanes.

   ``OpposingTraffic`` in Qtenv just after the two vessels pass near 142 s,
   showing their opposing trails, velocity arrows, and AIS VHF bursts
   delivered to the shore station.

As their longitudes move in opposite directions, the Class A vessel reports
13.6 knots on a course of about 90°, while the Class B vessel reports
9.7 knots on a course of about 270°. With seed 1, the shore station decodes
24 reports over 240 seconds.

Harbor maneuver
---------------

One Class A vessel follows the synthetic ``harbor.movements`` track at 6 m/s.
`BonnMotionMobility
<https://inet.omnetpp.org/docs/4.8/api/types/inet.mobility.single.BonnMotionMobility.html>`__
reads each waypoint as ``time x y``. Time is in seconds and distances are in
meters. Positive X points east and positive Y points south.

.. figure:: figures/harbor.svg
   :width: 100%
   :alt: Three 600 m legs run east, north and east. A one-minute stop separates the northbound leg from the last eastbound leg.

   The two timestamps at the upper corner on the left mark the start and end
   of a 60 s stop. Find the same interval on the speed plot at right.
   Position reports during the stop give zero speed over ground.

.. figure:: figures/qtenv-harbor-maneuver.png
   :width: 100%
   :alt: Qtenv view of HarborManeuver during the 200 to 260 second dwell at the northern waypoint.

   ``HarborManeuver`` in Qtenv during the 200–260 s dwell: the vessel holds
   position at the corner after completing its eastbound and northbound legs
   while continuing to transmit AIS position reports to shore.

.. list-table::
   :header-rows: 1

   * - Time
     - Vessel movement
     - Reported speed over ground
   * - 0–100 s
     - Travels east
     - 11.7 knots once reporting begins
   * - 100–200 s
     - Turns north
     - 11.7 knots
   * - 200–260 s
     - Holds position at the repeated waypoint
     - 0 knots
   * - 260–360 s
     - Resumes eastbound travel
     - 11.7 knots

During the 200–260 s stop, reported latitude and longitude remain steady,
course over ground is marked unavailable, and true heading preserves the
vessel's last orientation until eastbound motion resumes. With seed 1, the
shore station decodes 45 reports over 360 seconds, including six reports
transmitted during the stop.

A Coruña chart variants
-----------------------

``ChartedOpposingTraffic`` and ``ChartedHarborManeuver`` map the same lane
speeds and maneuver dwell onto geographic waypoints off A Coruña, adding an
offline nautical chart, a UTC clock starting at 08:00 UTC on June 14, 2026,
and vessel icons rotated to their projected direction of travel. Run them from
the same directory:

.. code-block:: sh

   ardora --release -u Qtenv -i ../../../examples/mobility/maritime/images -c ChartedOpposingTraffic
   ardora --release -u Qtenv -i ../../../examples/mobility/maritime/images -c ChartedHarborManeuver

Zoom out to frame the chart and UTC clock together, and watch the cargo ship's
trail turn north and pause at the repeated waypoint in
``ChartedHarborManeuver``. The chart and waypoint files are local assets whose
map source and attribution are documented in
``examples/mobility/maritime/README.md``.

In :doc:`../../vesseltracking/doc/index`, compare what shore sees when a
stationary vessel keeps reporting and when a moving vessel falls silent and
drops off the track.
