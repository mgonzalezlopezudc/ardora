Following a ship from an AIS report
===================================

A ship making 5 m/s can cover 150 m between two position reports 30 s
apart. On a straight leg you might predict its next position to the metre.
Let it turn just after the first report and you could put it outside the
channel.

The gap in the log is the same length either way. What did the coast
station know going into it?

Follow one turn from the vessel's motion model through an Automatic
Identification System (AIS) broadcast to the shore tracker. Then
add ships to change the interference at the receiver. The chart
and controller experiments show how the same gap affects software
that uses the reports.

On the ship, :ned:`AisReporting` reads the current motion and :ned:`AisMac`
chooses when to transmit. At shore, :ned:`AisVesselTracker` can use only the
reports that the station decodes. Start with the vessel’s position at the time
of the last report. Compare it with the tracker’s prediction and the vessel’s
actual position at the end of the gap.

.. figure:: vesselmobility/doc/figures/harbor.svg
   :width: 100%
   :alt: A vessel follows a waypoint route through the harbor.

   Comparing a ship's continuous waypoint trajectory with the discrete position
   reports decoded ashore. Turns that occur between scheduled reporting
   intervals expose the limits of dead-reckoning extrapolation.

.. toctree::
   :maxdepth: 1

   chart/doc/index
   vesselmobility/doc/index
   ../wireless/maritimepropagation/doc/index
   phy/doc/index
   space/doc/index
   access/doc/index
   multislot/doc/index
   control/doc/index
   trafficdensity/doc/index
   vesseltracking/doc/index
   nmea/doc/index
   cosimulation/doc/index

Diagnostic workflow: where did a missing position go?
-----------------------------------------------------

If a ship keeps moving while its symbol freezes on the shore display, work
back from the tracker to the transmitter.

1. **Tracker.** Did the last decoded report contain a valid position?
   An unavailable position leaves the previous fix in place.
2. **Receiver.** If the receiver decoded nothing, check whether a burst
   reached the antenna. Was it below sensitivity? Did another transmission
   overlap the training sequence?
3. **Transmitter and path.** If no burst arrived, check the vessel’s TDMA
   slots, reporting interval and the geometry of the path over water.

To see how a vessel can share its VHF radios with application traffic while
keeping AIS slots available, try :doc:`../vdes/asmoffloading/doc/index`.
