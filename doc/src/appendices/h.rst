Appendix H. Experimental datasets and measurement provenance
==============================================================

A dataset can validate only a quantity it observes, under conditions
represented in that dataset. Record the source, location, time, units,
processing, model settings and the difference being compared. Keep simulated
or calculated quantities distinct from instrument observations.

.. list-table:: Measurement and replay examples
   :header-rows: 1
   :widths: 23 30 27 20

   * - Source and recipe
     - Observed or supplied quantity
     - Comparison
     - Limit
   * - ITU-R Study Group 3 record 200534, ``showcases/maritimecoast/MEASUREMENTS.md``.
     - Field strength on the Kippure–Dalton fixed radio path.
     - Measured and P.1812-8 predicted levels at several time-exceeded percentages.
     - One fixed broadcast path does not validate packet delivery to a moving AIS vessel.
   * - NOAA San Francisco tide gauge, ``showcases/maritimecoast/README.md``.
     - Water level relative to mean lower low water.
     - Five rounded levels in received AIS weather messages, prediction error evaluated separately.
     - A level at this gauge is not seabed depth or a measurement at A Coruña.
   * - HydrOffice sound-speed cast, ``showcases/maritimecoast/acoustic/README.md``.
     - Sound speed as a function of depth.
     - Integrate 79 layer travel times and compare propagation models.
     - Arrival times are calculated from the cast, not recorded travel times.
   * - BELLHOP generated channel, :doc:`/showcases/underwater/bellhop/doc/index`.
     - Solver-predicted arrivals from specified environment and geometry.
     - Replay delay, effective gain and delay spread.
     - A solver output is not a sea-trial measurement or a full modem waveform.

For the radio example the 50% exceeded field is 19 dBµV/m measured and
18.143 dBµV/m predicted. At 10%, the values are 21 and 39.968 dBµV/m.
Agreement at the median does not establish agreement in the upper tail.
:doc:`Chapter 47 <../users-guide/measured-links>` explains the calculations
and the download recipes. For reproducible comparisons, retain versions,
seed, input files, configuration, commands and output with the evidence.
See :doc:`../researchers-guide/reporting`.

Which time should you compare?
------------------------------

For the sound-speed cast, the documented 79-layer integration gives
11.448005 ms. The two modeled comparisons are 11.740000 ms with constant
1,500 m/s and 11.446660 ms with a linear endpoint profile. Compare starts
of transmission and reception, since measuring to reception completion
would include the frame's 1.1 s airtime. The source and processing recipe
are in ``showcases/maritimecoast/acoustic/README.md``. This is a calculation
using a measured profile, rather than a measured arrival-time validation.
