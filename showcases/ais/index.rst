Following a ship from an AIS report
===================================

A ship moving at 5 m/s covers 150 m during a 30 s gap between
position reports. A prediction along its old course could be
accurate to the metre or point well outside the channel. What
happened during those 30 seconds?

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

A ship can be steaming smoothly through a harbor while its symbol on a shore
display freezes in place. To find the root cause quickly, always work backward
from the shore tracker down to the transmitter:

1. **Tracker layer:** If a recent report was decoded, verify whether its
   position fields were actually valid (an unavailable position never refreshes
   a retained fix).
2. **Physical receiver:** If no report decoded, check whether RF bursts
   physically reached the antenna—they may have dropped below sensitivity or
   overlapped an interfering transmission during the training sequence.
3. **Channel access and propagation:** If no burst arrived at all, inspect the
   vessel's TDMA slot schedule, reporting interval, and over-water propagation
   geometry.

Each showcase in the list above isolates one link in this diagnostic chain.
Once you are ready to study how non-safety application traffic shares a
vessel's VHF radios without crowding AIS, continue with
:doc:`../vdes/asmoffloading/doc/index`.
