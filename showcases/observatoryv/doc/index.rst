Can a second sensor prevent a false alarm?
==========================================

A sensor reports warm water. Should the fleet change course? In these
simulations, accepting a single high reading from the rotating sensors
produced **4,353 unmatched warnings** across 12 deployments. Requiring a
second nearby sensor reduced that count to **one**. Both policies
received the same packets.

Follow an alert in sector 12
----------------------------

The first warm patch in the reference run appears 200 minutes after
deployment. Two instruments see it in slot 10, but the sites are too
far apart to corroborate each other. In slot 11, a third report provides
a nearby witness. Shore raises a warning at minute 240.

.. figure:: slot11.png
   :alt: Fusion Qtenv replay showing sector 12 outlined in blue after two nearby readings agreed.

   The blue outline marks the alert. The map contains 1,024 fresh
   sites, even though only 197 reports arrived in this slot.

.. figure:: slot12.png
   :alt: Fusion Qtenv replay of the next slot with sector 12 filled in blue and the collector velocity in the log.

   In slot 12 the fleet receives the request. Collector 12 starts moving
   southwest. By slot 13 it has moved 70 metres west and 45 metres south.

These Qtenv snapshots display archived positions at the start of each
slot and receipt counts at its end. The Qtenv clock shows initialization.
The experiment itself runs as a standalone C++ model.

Compare four decisions
----------------------

.. list-table:: Twelve 180-day deployments per policy
   :header-rows: 1

   * - Policy
     - Fresh map
     - Events detected
     - Unmatched warnings
   * - Three-hour sampling
     - 97.03%
     - 703 of 2,160
     - 2,173
   * - Rotating sensors
     - 97.45%
     - 2,065 of 2,160
     - 4,353
   * - Add corroboration
     - 97.45%
     - 2,071 of 2,160
     - 1
   * - Add fleet response and routing
     - 99.98%
     - 2,158 of 2,160
     - 1

Why can requiring more evidence increase detection? A nuisance spike
can trigger a warning just before a real event. The system then
suppresses further warnings for two hours. Requiring corroboration
can leave that opportunity open.

The last policy missed two events. Both began with a one-hour
interruption. By the time the backlog reached shore, too few neighbouring
reports were within the 40-minute warning limit. A stored observation
can still update the map after its value as a warning has expired.

:download:`Open the offline explorer <explorer.html>` to compare each
seed and follow the first deployment day by day. Try the unmatched
warning metric before switching to recall. The results depend on the
synthetic patch size, independent spikes, power budget and simplified
acoustic access rules. Field calibration remains open.

For the reproduction commands and detailed assumptions, see
``showcases/observatoryv/README.md`` and ``audit/ocean/v/README.md``.
