Measuring motion from the spacing of JANUS arrivals
===================================================

A sensor transmits at regular intervals, yet a buoy receives
two reports farther apart in time. Has the reporting clock
changed? Subtract the first packet's travel time from the
second's to find the extra gap due to motion.

In ARDORA the buoy stays at ``(200, 150, 0) m``. A JANUS sensor
follows a three-dimensional BonnMotion track. It holds position
through 4 s, moves between 4 and 7 s and stops again. Use the first
two packets to measure the path before and after the move.

:ned:`MarineTraceMobility` supplies the moving node’s position.
:ned:`AcousticRadioMedium` uses the distance to the buoy to determine the
travel time of each acoustic burst. Pair each :ned:`JanusRadio` transmission
with its own arrival. If the **departure** spacing stays fixed while the
**arrival** spacing grows, the second signal spent longer in the water.

.. figure:: figures/mobility-link.svg
   :width: 100%
   :alt: Sensor positions 150 and 300 m from the buoy form a triangle with 180 m horizontal and 240 m vertical offsets at the second send.

   Sensor trajectory (dashed line) and the two acoustic propagation paths
   (green lines) at the first two packet departures.

.. video:: mobility-packets.mp4
   :width: 100%
   :align: center

``MobileNodes``, run 0. The second frame takes twice as long to cross the
water as the first. Compare the travel times while the sender keeps a 5 s
reporting interval.

Recover motion from arrival spacing
-----------------------------------

A receiver that knows a transmitter's departure period :math:`\Delta t_{\text{dep}}`
can detect range changes directly from packet interarrival times without
knowing the absolute departure clock. Writing each arrival as departure plus
one-way propagation delay, :math:`t_{\text{arr},k} = t_{\text{dep},k} + \tau_k`,
and subtracting consecutive arrivals gives

.. math::

   \Delta t_{\text{arr}} = t_{\text{arr},2} - t_{\text{arr},1} = \Delta t_{\text{dep}} + (\tau_2 - \tau_1) = \Delta t_{\text{dep}} + \frac{\Delta d}{c}.

Here, the first two arrivals are separated by 5.1 s against a 5 s transmit
period, revealing :math:`\tau_2 - \tau_1 = 0.1\text{ s}` of additional flight
time. At c = 1,500 m/s, that extra 100 ms corresponds to Δd = 150 m of added
slant range. The sensor descends from 150 to 240 m and moves 180 m
horizontally. Using depth alone misses that second change. The straight-line
distance to the buoy becomes :math:`\sqrt{180^2 + 240^2} = 300\text{ m}`.

Notice the geometric limit of single-buoy timing: infinitely many 3D paths
connect two spheres of radii 150 m and 300 m around the buoy. Even a
noise-free pair of arrival timestamps cannot distinguish which horizontal
bearing the sensor took; the BonnMotion trace supplies that missing directional
information.

Reading a track as a sequence of experiments
--------------------------------------------

The network comprises two half-duplex NATO JANUS (ANEP-87) nodes operating in
the original acoustic band. Node 0 supplies an eight-byte baseline packet
(1.1 s frame duration) to its MAC every five seconds, while node 1 (the buoy)
listens passively throughout the 30 s simulation. Because node 0's MAC performs
a 2.2 s initial channel observation before its first departure, the entire
first frame reaches the buoy at 3.4 s—safely before the sensor begins moving
at 4 s.

Inspect the BonnMotion trace file below. Each four-tuple specifies time in
seconds followed by (x, y, z) coordinates in meters: repeated
coordinates at consecutive timestamps define a stationary dwell, whereas a
change between timestamps defines linear motion across that interval.

.. literalinclude:: ../../../examples/janus/mobile-node.trace
   :language: text

The identical coordinates at 0 s and 4 s hold the sensor stationary for the
first packet, and the transit finishes at 7 s—just ahead of the second
departure at 7.2 s. One run gives you two measurements with the sender at rest at different
distances. The move between them takes just three seconds to make the change
in delay easy to spot. This speed is artificial.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 54-63

The mobility module parses the first 3D trajectory from the file using the
configured node identifier to select its row. Keep in mind that the
application's mobility flag is purely a packet-header metadata field and does
not move the node; the radio's physical location is governed exclusively by the
mobility module.

As a quick check before looking at the plot, predict the *third* reception.
Because the sensor remains stationary at its second position, the third report
departs at 12.2 s and begins arriving at 12.4 s, restoring the interarrival
spacing to exactly 5 s. In general, a permanent step change in propagation
delay produces only a *transient* shift in packet spacing.

When running in Qtenv from ``showcases/janus``, distinguish the sensor's
current icon from its purple trajectory trail: the purple segment connects the
sensor's two positions, not the acoustic ray paths. The buoy remains directly
above the starting location, so the second acoustic signal travels diagonally
upward to that same buoy.

Check the two positions
-----------------------

.. code-block:: sh

   ardora --release -u Qtenv -c MobileNodes

.. list-table::
   :header-rows: 1

   * - Packet
     - Sensor position
     - Distance to buoy
     - Departure
     - Arrival
     - Propagation delay
   * - First
     - ``(200, 150, -150) m``
     - 150 m
     - 2.2 s
     - 2.3 s
     - 100 ms
   * - Second
     - ``(380, 150, -240) m``
     - 300 m
     - 7.2 s
     - 7.4 s
     - 200 ms

All six packets in the 30 s run are received cleanly by the buoy. Inspecting
the sender's coordinates in each transmission record confirms that the second
position lies 180 m horizontally and 240 m vertically from the buoy, yielding a
straight-line slant range of 300 m. At 1500 m/s, doubling the slant range
doubles the propagation delay from 100 ms to 200 ms while the departure cadence
remains fixed at 5 s.

.. figure:: figures/mobility.svg
   :alt: Six departures at five-second intervals. The first packet travels 150 metres in 100 milliseconds. The remaining five travel 300 metres in 200 milliseconds.

   Paired departure and arrival timestamps for all six packets. The sensor
   relocates between the first and second transmissions, permanently shifting
   the propagation delay from 100 ms to 200 ms.

.. figure:: figures/qtenv-mobility.webp
   :alt: Qtenv at 7.2 seconds shows the moving sensor's purple trail down and to the right of its starting position.

   Qtenv side view of ``MobileNodes`` at 7.2 s, as the sensor reaches the end
   of its purple trajectory trail and transmits its second packet.
