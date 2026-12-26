Satellite and coastal AIS reception
===================================

Each coast station decodes seven reports from the ship nearby. Put a receiver
in low Earth orbit (LEO), where it can hear both ships, and in one run it
decodes **none of the fourteen**. What did the coast stations gain by being
unable to hear each other’s ships?

Each ship is only 1.1 km from its own coast station. The ships
are 222 km apart, so the distant ship falls below the local
receiver's sensitivity. From orbit the two paths are both about
610 km long. The same slot can now carry two signals of nearly
equal power.

Each ship sends six position reports between 60 and 120 s. Its first
slot recurs one minute later, so a seventh report arrives before the
simulation ends at 121 s. Matching slot choices in
``SatelliteOverlap`` give **0 of 14** satellite decodes. Separate
the slots in ``SatelliteDiversity`` and the satellite decodes **all
14**. Use the blocked path in the figure to distinguish interference
from loss of visibility.

The **footprint** is the part of Earth visible to a receiver in orbit. In
:ned:`AisFootprint` each :ned:`AisVessel` broadcasts once per scheduled
report. The two coast stations and :ned:`AisSatelliteMonitor` listen to those
same broadcasts through :ned:`AisRadioMedium`. Use
:ned:`AisMeasurementObserver` to put receptions of the same transmission side
by side. If only the satellite misses it, inspect which other bursts reached
that receiver at the same time.

.. figure:: satellite-ais-footprint.svg
   :width: 100%
   :align: center
   :alt: Two ships separated by 222 km each sit 1.1 km from a coast station and 610 km below a LEO satellite. Equal MAC seeds cause 0 satellite decodes in SatelliteOverlap, while separate seeds decode all 14 in SatelliteDiversity, and Earth occultation blocks all 14 in SatelliteOcculted.

   Pass geometry (left) and reception counts across the three satellite controls
   (right). A wide spaceborne footprint turns two vessels that are invisible to
   each other's coastal receivers into equal-power co-channel interferers.

Reproduce the comparison
------------------------

Follow the :doc:`release build instructions </install>`. Keep INET's
``PhysicalEnvironment`` feature enabled, as it is by default in INET 4.8.0.
From ``showcases/ais/space``, run the
following commands with a fresh results directory.

.. code-block:: sh

   python3 check.py --mode release --results results/footprint
   python3 ../analysis/fusion.py results/footprint/SatelliteDiversity-0.csv \
       --start-s 60 --freshness-s 11 --initial-error-m 5 --speed-bound-mps 2

The checker runs ten propagation and footprint cases and nine co-site
cases. To inspect just the collisions in Qtenv, run
``ardora --release -u Qtenv -c SatelliteOverlap -r 0``. Inspect the two
first admissions at about 60.773 s. Both use 161.975 MHz. The satellite
reports two failed physical receptions and neither report reaches its
AIS application.

.. list-table::
   :header-rows: 1

   * - Configuration
     - Coast 0
     - Coast 1
     - Satellite
     - Unique
     - Duplicate copies
   * - SatelliteOverlap
     - 7
     - 7
     - 0
     - 14
     - 0
   * - SatelliteDiversity
     - 7
     - 7
     - 14
     - 14
     - 14
   * - SatelliteOcculted
     - 7
     - 7
     - 0
     - 14
     - 0

The ships are stationary at longitudes −1° and +1° on the equator.
The satellite follows three prescribed Earth-centred samples near a
600 km altitude. Its receiver uses the ordinary dual-channel AIS
threshold model. The ``@vdesSatellite`` property activates the shared
WGS84 visibility and 3000 km slant-range checks. The occulted control
lies about 2896 km from each vessel, behind the Earth. Relative
Doppler, polarization and satellite antenna gain are outside this model.

The ground paths use free-space propagation with an explicit −75 dBm
receiver sensitivity to restrict the terrestrial footprint. Equal seeds
on separate MAC random streams deliberately align the selected slots.
The diversity case changes the second seed from 42 to 31. The numbers
illustrate one controlled collision mechanism. They give no estimate of
how frequently such collisions occur at sea.

Combine reception feeds
-----------------------

``fusion.py`` joins station reports to the exact transmission in the
observer CSV. A duplicate reception adds a feed to the original report.
The first valid decoded copy determines its availability. This uses
simulation identities unavailable in an ordinary NMEA feed and assumes
instantaneous delivery from each receiver to the fusion point.

Fresh time starts when a position is available and ends when its age
since transmission reaches the selected threshold. The denominator
includes time before the first fix and ships with transmissions but
no deliveries. Mean age covers only time with a known position. The
final uncertainty bound equals the assumed initial error plus the
maximum displacement since transmission. For example, the command
above gives a 25 m bound for a 10 s old fix. The 5 m and 2 m/s inputs
are illustrative assumptions supplied by the caller.

Change the maritime channel
---------------------------

* **FlatSea** compares free space with coherent direct and sea-reflected
  paths for a 10 m transmitting antenna and 20 m receiving antennas.
  At 10 km the received power decreases in this particular geometry.
* **Headland** inserts a 1 km wide opaque cuboid between the 1 km and
  10 km receivers. Only the more distant path is blocked.
* **RadioHorizon** uses spherical-Earth diffraction over a roughly
  40 km path and sweeps the effective radius factor through 1, 4/3
  and 2 as a sensitivity study of atmospheric refraction. Compare
  the recorded powers, as all three runs still deliver seven reports.

AIS on shared VDES equipment
----------------------------

In ``showcases/vdes/aiscoexistence``, ``Quiet`` and both ``Joint`` runs
use the same seven legacy position reports. A vessel receives these
reports while its other radios send an allocated 1200-byte VDE-TER
segment and an ASM broadcast. The VDE transfer finishes before the
first position report. At 71.36 s the vessel's own ASM transmission
overlaps the second report. With shared equipment the report is lost,
while ideal cross-service isolation preserves it.

.. list-table::
   :header-rows: 1

   * - Case
     - Unique reports
     - Mean age
     - Time fresh
   * - Quiet
     - 7 / 7
     - 5.03 s
     - 98.6%
   * - Joint, shared
     - 6 / 7
     - 6.72 s
     - 83.5%
   * - Joint, isolated
     - 7 / 7
     - 5.03 s
     - 98.6%

These are source-age metrics over [60, 121) s with an 11 s threshold.
The CSV also records the station's reception-age tracker every 100 ms.
``Hidden`` adds a second hidden transmitter that reuses the same seven slots.
Neither isolation setting recovers any of the fourteen co-channel reports.
``Busy`` adds 10 or 40 Class A vessels and pairs each workload across both
isolation settings. With ten additional vessels the receiving ship
decodes 68 of 77 reports using shared equipment and 69 with isolation.
With 40 additional vessels it decodes 164 and 165 of 285, respectively.
The one extra delivery in each pair illustrates how much loss remains
even after removing the local overlap. The experiment uses the VDES
equipment coordinator's overlap rule and provides no adjacent-channel
calibration.
