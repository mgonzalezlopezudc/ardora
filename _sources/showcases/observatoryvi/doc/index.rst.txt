What happens when the batteries run low?
=========================================

Every instrument was back online at the end of the simulated year.
That sounds reassuring until you look at days 80–159. In those 80 days
the fixed policy left **58.33% of site checks without power**. A final
battery count hides both the outage and the recovery.

:download:`Open the offline explorer <explorer.html>` and select the daily
power or energy measure. Follow seed 900 across the shortage, then
compare the other seeds in the annual results.

Follow one collection pass
--------------------------

Each of 32 vehicles visits a grid of 64 seabed instruments. Every
20 minutes it inspects a different site. In the responsive energy modes
an instrument forecasts its reserve and can increase the time between
samples. In the mixed mode it can also try light or a magnetic link
before using sound.

.. figure:: replay/optical.png
   :alt: Fusion replay showing an optical reading from site 1476 reaching the vehicle and shore.

   At slot 7200, site 1476 selects light. Its battery holds 30.52 J.
   The two receipt indicators count arrivals from that site in this slot.
   A queued reading can reach shore after its collection slot.

.. figure:: replay/magnetic.png
   :alt: Fusion replay of the near-field link for vehicle 12 and site 769.

   At slot 7205 the vehicle is close enough to site 769 for the magnetic
   link. A failed short-range attempt still costs energy.

Run ``showcases/observatoryvi/doc/replay/open.sh`` from a configured
checkout and start the Qtenv run. Select a vehicle and site, then move
the slot slider. The window replays the first eight sites in each sector
on day 100, counting from day zero. The controls read the recorded trace.

How much does the choice of link matter?
----------------------------------------

.. list-table:: Annual means across eight paired deployments
   :header-rows: 1

   * - Policy
     - Fresh sites
     - Events detected
     - Sensor radio energy
   * - Fixed, acoustic
     - 86.96%
     - 23.97%
     - 9.65 kJ
   * - Managed, acoustic
     - 96.21%
     - 33.18%
     - 10.43 kJ
   * - Managed, mixed
     - 96.21%
     - 33.22%
     - 10.18 kJ

The mixed policy registered one more detection than managed acoustics
across 2,920 events. The paired interval includes zero. A larger change
came from keeping instruments powered with duty control and maintenance.

Why are so many events missed?
------------------------------

The warning rule needs two nearby readings of at least 17 °C. In the
cold season a two-degree rise can leave both sensors below that threshold.
During warmer periods two neighbouring sensors can cross the threshold
even outside the affected patch. In 1,341 simulated events no affected
site reached the threshold at any point in the event.

Try comparing freshness with event detection in the explorer. A fresh
reading below the alarm threshold updates the map silently.

The year-long experiment uses a simplified contact and gateway model.
A separate packet experiment measures six readings over each of three
acoustic access profiles. The native timing sets a service limit in the
annual model. The acoustic propagation scenarios and temperature fields
are synthetic. See ``audit/ocean/vi/README.md`` for the uncertainty
analysis and ``showcases/observatoryvi/README.md`` for reproduction.
