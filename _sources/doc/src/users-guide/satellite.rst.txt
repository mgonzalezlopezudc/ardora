11. Maritime satellite communications
=====================================

.. image:: ../chapter-art/users-guide/satellite-pass.webp
   :class: chapter-art
   :width: 100%
   :alt: A low-orbit satellite passes over the Atlantic and the Galician coast as the sun rises.

A satellite rises above a ship's horizon. Is there enough time to upload
a survey file before it sets? Predict the answer from geometry first. Then
account for the bulletin, grant, transmission and acknowledgment. Visibility
alone does not establish that the ship can use the service or that the
file reaches its final destination.

:doc:`Chapter 10 <ch-vdes>` introduced the shared equipment
and terrestrial grants. This chapter follows VDE-SAT through a pass and
distinguishes the ship's schedule from the satellite's visible position.

Geometry and duration of a satellite pass
-----------------------------------------

Stand on deck and picture a satellite passing directly overhead. At that
instant the range equals its altitude. As it moves toward the horizon the
range grows even if the altitude stays constant. A pass that peaks away
from the zenith has a greater minimum range. The same transmitter
power must now illuminate a larger area. Doubling the range costs about
6 dB in free space and doubles the flight time.

How much of a pass can you use?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Stand facing the horizon. Rotate your gaze upwards until you see
the satellite. That angle is its **elevation**. Here we measure
elevation in degrees. On the :doc:`seabed cross-section <chart>`
we used the same word for a height in metres. Straight overhead
is the **zenith**, at 90°. A minimum elevation, sometimes called an
elevation mask, excludes the low part of the sky where an obstruction
on deck could block the path. Altitude measures height above Earth.
Slant range measures distance from the ship.

.. figure:: maritime/elevation.svg
   :width: 100%
   :alt: At 600 km altitude, a pass through the zenith lasts 510 seconds above 10 degrees and 247 seconds above 30 degrees. The corresponding longest paths are 1,932 and 1,075 km.

   Follow the curve from left to right. At each pair of dots the
   satellite crosses the same elevation on the way up and down.
   The bars measure time above each limit. Range labels apply at
   the dots, where the path is longest for that limit.

Try changing the minimum elevation from 10° to 30° in the
:ref:`orbit calculator <maritime-explorer-vdesat>`. The longest
one-way flight shrinks from about 6.4 to 3.6 ms. In exchange you give
up **263 seconds** of visibility. For an upload that needs five minutes,
the higher mask rules out a continuous transfer even with immediate
access. The lower mask leaves time, provided you can use the service.

The plot assumes a fixed observer on a spherical Earth of radius
6,371 km and a circular orbit directly overhead. It also neglects
Earth's rotation when calculating the angular speed relative to the
observer. A pass to one side can peak below the mask. Even at zero elevation the 600 km orbit
has a slant range of only about 2,829 km, by Pythagoras on the
tangent to Earth. The model's separate 3,000 km ceiling can matter
for higher orbits.

Where do those 510 seconds come from?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The ship measures an angle above its **local horizon**. The orbit
clock measures an angle around **Earth's centre**. To convert between
them, join the ship, the satellite and Earth's centre in a triangle.

.. figure:: maritime/pass-geometry.svg
   :width: 690px
   :alt: At the ship, the radius is perpendicular to the local horizon. The line of sight makes angle E above that horizon. At Earth's centre the angle between the ship and satellite is phi.

   At the ship, start at the horizon and look up through angle
   :math:`E`. At the centre, start on the radius through the ship
   and turn through angle :math:`\phi`. The drawing exaggerates
   altitude so that you can see both angles.

The angle inside the triangle at the ship is :math:`90^\circ+E`.
That leaves :math:`90^\circ-E-\phi` at the satellite. Apply the
sine rule to the two known sides, Earth's radius :math:`R` and the
orbital radius :math:`R+h`.

.. math::

   \frac{\cos(E+\phi)}{R} = \frac{\cos E}{R+h},
   \qquad
   \phi = \arccos\!\left(\frac{R}{R+h}\cos E\right)-E.

At 600 km altitude and 10° elevation, :math:`\phi` is 15.84°.
An overhead pass sweeps out that angle twice, once on approach
and once on departure. A circular orbit covers equal angles in
equal times. The calculator uses the orbital angular speed relative to
a fixed observer and a period of 5,792 s at this altitude. The ship sees about :math:`2\times15.84/360` of one
orbit, or **510 s**. At 30° elevation, try the same calculation with a central
angle of 7.68°. To check the ranges on the plot, use the cosine
rule on the same triangle, keeping all lengths in kilometres.

.. math::

   d_{\rm slant} = \sqrt{R^2+(R+h)^2-2R(R+h)\cos\phi}.

At the 10° crossing the path is about 1,932 km. Overhead,
:math:`\phi=0` and the path shrinks to the altitude, 600 km.

If a complete transfer needs five minutes, how long after the
10° crossing can it start? At most 210 s later. Every second spent
waiting for a bulletin or a grant comes out of that allowance.

For slant range :math:`d_{\text{slant}}` in metres and carrier
frequency :math:`f` in hertz, the free-space path loss (FSPL)
and flight time follow from the speed of light :math:`c` in m/s.

.. math::

   \text{FSPL}_{\text{dB}} = 20\log_{10}\!\left(\frac{4\pi d_{\text{slant}} f}{c}\right), \qquad
   \tau = \frac{d_{\text{slant}}}{c}

A satellite can be in view while the transmitter is busy or the
ship is still waiting for a usable bulletin. The geometric window
is an upper bound on the time available to this transfer.
For example, if acquisition consumes 60 s of the 510 s pass, no more
than 450 s remain for the upload and its protocol exchanges. Further
waiting for allocations or acknowledgments reduces that time again.

Raise the minimum elevation from 10° to 20° while keeping the orbit
at 600 km. Which ends of the pass disappear? The model assumes an
overhead crossing, so the low-elevation intervals at both the beginning
and end disappear. It treats equally spaced satellites as a timing
exercise. Use the pacing control to see how many submissions could
start during one window. A start still needs a working onward link.

.. raw:: html
   :file: ../instruments/vdesat.html

Satellite access and bulletin acquisition
-----------------------------------------

Use the spherical calculation to estimate how much time might be
available. Now check the simulated trajectory. In the scenario,
:ned:`VdesSatellite` and :ned:`VdesSatelliteRadioMedium` use INET’s
`Wgs84EcefGeographicCoordinateSystem <https://inet.omnetpp.org/docs/4.8/api/types/inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem.html>`__.
Positions are in metres from Earth's centre on axes that rotate
with Earth (Earth-centred, Earth-fixed or ECEF). Give the ship and
satellite the same time origin in UTC. Otherwise the ship may try
to use a schedule for a different part of the pass.

The medium tests the path against the WGS84 reference ellipsoid,
a slightly flattened model of Earth. A ray must clear it, and
the slant range must be at most 3,000 km. The 10° and 30° masks
in the calculation are choices, not configured receiver limits.

To enable satellite service on a vessel, set ``enableSat = true`` and bind the
application explicitly to its satellite socket. Before transmitting over the
satellite service, the vessel must acquire a complete **satellite bulletin**. The model uses two satellite channel pairs.

* **Pair A** carries satellite discovery, paging, short messages, and
  fixed-mode data sessions. Short uplinks carry **1 application byte**. Short
  downlinks carry up to **23 bytes**. Addressed segments use selective
  acknowledgments (SACK), whereas broadcast segments are sent without receiver
  acknowledgments.
* **Pair C** (enabled by activating channel sharing on both satellite and
  vessel) adds shared uplink/downlink data capacity whose assignments are
  advertised via Pair-A control messages. Whenever a vessel is inside coastal
  coverage, it checks decoded shore maps and assignments before transmitting on
  the shared uplink band so satellite traffic yields to terrestrial coastal
  grants. Pair A remains the discovery channel. When planning shared
  equipment use, start with **AIS > ASM > VDE-TER > VDE-SAT**.
  This order cannot resolve every simultaneous event. If terrestrial
  access and a satellite bulletin tie, their insertion order matters.

Choosing a downlink when the terrestrial margin is unknown
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

A satellite can know the power of its own transmission without knowing
how well a ship hears its neighbour. In one simulated crossing, a ship
received all 192 terrestrial messages while the satellite transmitted
at 3.125 W on Pair C. Reducing the neighbouring transmitter from 4 to
3 µW at the same 1 km separation cost the receiver all 16 messages
that overlapped satellite data. The satellite schedule had not changed.

To give terrestrial delivery priority when planning a shared network,
enable the following policy on the satellite.

.. code-block:: ini

   *.satellite.satMac.requireSharedDownlinkPowerLimit = true

With the default limit of zero, the satellite sends data segments on
Pair A. If you have established a power ceiling for the weakest
terrestrial link in the footprint, set ``sharedDownlinkPowerLimit``
in watts. A positive ceiling allows the satellite to consider Pair C
when its configured ``transmitPower`` is at or below that ceiling.
The usual sharing, flux and reservation checks still apply.

The MAC chooses the channel before dividing the segment into fragments.
It keeps the configured transmit power. In the crossing above, a 900-byte
segment needed two fragments on Pair A, increasing mean delivery time
from about 31 to 47 seconds. The ceiling is an operator input, so it
cannot track changes in receiver conditions. Leave it at zero if the
available evidence does not cover the whole footprint. This optional
model policy is off by default and affects only satellite data downlinks.

What if ships could report their reception conditions?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Enable ``adaptiveSharedDownlink`` to explore this question. In the
`receiver feedback experiment
<https://github.com/mgonzalezlopezudc/ardora/blob/main/audit/coexistence/README.md>`__,
the satellite starts on Pair A. To consider Pair C it needs a positive
power ceiling and a recent successful report from each monitored radio.
A weak or failed reception vetoes sharing for the full report lifetime.
An expired report can therefore change the next grant even if neither
vessel moves. If permission lapses after the shared grant, the satellite
can interrupt the transfer before its next burst.

In the 240-run comparison, a 120 fW minimum signal and a 60 s lifetime
preserved all 1,152 terrestrial deliveries. Mean satellite delay fell
from 47.2 s on Pair A to 40.3 s with feedback. Lowering the threshold
to 50 fW cost 16 terrestrial deliveries across the two weakest links.
The reports arrive instantly and cost no airtime in this experiment.
Only completed receiver attempts generate reports. A local transmission
can abort a reception before it generates feedback.
A ship outside the monitored set has no way to veto a transmission.

How much of the wait is flight time?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Run ``VdeSatAccess`` and ``VdeSatDataTransfer`` in ``examples/vdes``.
Both use the short trajectory in ``VdesSatelliteHarbor.ned``. The
satellite starts 600 km overhead and moves just 20 km in 240 s.
This keeps the flight time close to 2 ms while we study access.
Use the constellation example below to study a change of pass.
The network sets the ships' coordinates and omits the shore station.
This explains the warnings about four unused position settings from
the terrestrial network in ``[General]``.

.. code-block:: bash

   results=$(mktemp -d)
   for cfg in VdeSatAccess VdeSatDataTransfer; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 \
           --result-dir="$results/$cfg" > "$results/$cfg.log"
       grep -F 'satApp]' "$results/$cfg.log"
   done

Follow the upload from ``ship[0]`` in each log. The first bulletin
burst starts at 59.998 s. The ship has a complete bulletin at about
62.392 s, when ``activeSatelliteId:vector`` on ``ship[0].satMac`` first
shows 1. In both runs the ship submits its upload at 64 s.

* **One byte.** The ship sends the short message at 76.8 s. The
  satellite application receives it at 76.927 s. The ship learns
  of success at 81.992 s.
* **1,500 bytes.** The ship uses the same opportunity at 76.8 s to
  request capacity. The satellite starts sending the grant at 81.598 s.
  Look for ``fragment 0`` through ``fragment 20`` in the ship's MAC log.
  The first starts at 94.4 s. The satellite application receives the
  complete segment at 94.954 s and the ship learns of success at 101.192 s.

The longer upload waits **30.4 s** before its first data fragment
leaves. Only about 0.554 s separates that start from delivery. At
106 s the satellite submits a separate downlink to ``ship[1]``. Keep
it out of the upload timing. Neither run includes a shore station.

In ``TerrestrialSatelliteSharing``, watch what happens when the two
services share the frequency band on Pair C.

``IntegratedVdes`` runs all four services together. Repeat it with VDE
application traffic disabled to see what the other services can send on their
own. Use ``VdesScalability`` to vary the fleet size or to watch a station stop
and restart during a run.

Multi-satellite LEO constellations and pass handovers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Imagine taking a photograph of the sky at 150 s in the
:doc:`constellation experiment </showcases/vdes/constellation/doc/index>`.
A satellite could appear in the picture while the ship has no usable
schedule. The first schedule expired at 120 s. The next becomes active
on the ship at about 182.39 s.

Read ``activeSatelliteId:vector`` at the vessel's :ned:`VdeSatMac`.
A zero means no active bulletin. The sequence 1 → 0 → 2 → 0 records
two acquisitions separated by a gap. The scalar ``satelliteHandovers:last``
counts **both acquisitions**, including the first one. It cannot tell
you the length of the gap or whether an upload reached shore.

.. figure:: maritime/vdes-ter-sat-handover.svg
   :width: 100%
   :align: center
   :alt: Left panel shows VDE-TER coastal bulletin zones, overlap lock, autonomous fallback, and 16 kB rate-adaptation speedup from 19.6 s to 10.0 s. Right panel shows a multi-satellite VDE-SAT LEO pass handover and Pair A vs. Pair C rules.

   The left panel recalls the terrestrial coverage and rate example from
   :doc:`Chapter 10 <ch-vdes>`. On the right, follow the vessel from one satellite to
   the next. Visibility of the second satellite does not establish when
   its bulletin becomes active. Use the vector to measure that gap.

**Plan a pass.** Use the :ref:`explorer <maritime-explorer-vdesat>`
to estimate a duration and export one illustrative ground contact.
For sampled satellite positions and bulletin schedules, use
``showcases/vdes/constellation/generate_leo_pass.py``. The script
accounts for orbital inclination and Earth rotation. Check the ship
coordinates and sampling interval before comparing it with the
overhead calculation.

Detecting the start of a bulletin
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose two satellites transmit at the same time. A receiver can
recognize a known pattern at the start of each transmission even
when it cannot recover either message. The two **training sequences**
SS0 and SS1 give the receiver patterns to look for. Comparing the
incoming signal with a copy of each pattern is called correlation.
A peak suggests where the pattern started.

The :doc:`VDES showcases </showcases/vdes/index>` use packet-level
reception thresholds. On :ned:`VdesCoSiteRadio`, the optional
``bulletinCorrelation`` threshold defaults to zero, which turns
the training check off. A positive threshold up to 1 enables it.
For example, ``bulletinCodes = 3`` means that the detector found
both patterns. It tells you neither how many satellites used each
pattern nor how many bulletins the ship decoded. Look for an active
schedule at the MAC before counting a service opportunity.

The check reconstructs the training sequences for Link IDs 25 and
32 using the modelled powers and arrival times. It assumes corrected
carrier frequency and omits the payload waveform, phase and sampled
noise. This limits what the experiment can establish about reception
under ITU-R M.2092-2 Annex 5 §2.5.2 and Annex 6 §5. For field
predictions, the propagation loss, receiver error curves and
partial-band interference model also need independent calibration.

The applications carried over these links still have to interpret the
information and decide when it becomes obsolete. Continue with
:doc:`Chapter 12 <maritime-services>` to follow a warning and its cancellation across
two coast stations. To compare radio with an underwater link, continue
with :doc:`Chapter 13 <water-column>` and :doc:`Chapter 17 <ch-acoustic>`. Sound at
1,500 m/s travels just **3 m** in the 2 ms a radio signal takes to reach
a satellite 600 km overhead. For the buoy's choice of a surface link,
see :doc:`Chapter 37 <ch-observations>`.

Exercises and sources
---------------------

1. The 600 km overhead pass lasts 510 s above 10°. If acquisition takes
   60 s and a complete exchange takes 300 s, at most **150 s** remain
   for additional waiting. This is a timing budget, not a delivery
   guarantee. Repeat above 30°. The 247 s geometric window is already
   shorter than the exchange.
2. In the constellation example, calculate the interval between expiry at
   120 s and acquisition at about 182.39 s. The answer is **62.39 s**.
   Confirm it from ``activeSatelliteId:vector`` and explain why the
   handover count cannot give this duration.
3. Run ``VdeSatAccess`` before ``VdeSatDataTransfer`` from
   ``examples/vdes``. Trace bulletin acquisition and the short exchange,
   then follow the grant, fragments and acknowledgment of an addressed
   segment. If a satellite is visible but no data start, inspect the
   bulletin and grant before diagnosing propagation. A successful
   satellite reception alone does not demonstrate onward shore delivery.

`ITU-R M.2092-2 <https://www.itu.int/dms_pubrec/itu-r/rec/m/R-REC-M.2092-2-202602-I%21%21PDF-E.pdf>`__
provides the VDES specification. The `VDES model coverage
<https://github.com/mgonzalezlopezudc/ardora/blob/main/doc/project/evidence/model/vdes/coverage.md>`__
records implemented behavior and gaps. The spherical calculation is an
illustration, while the simulated path uses an ellipsoid and a separate
range limit. Neither establishes the performance of a deployed service.
