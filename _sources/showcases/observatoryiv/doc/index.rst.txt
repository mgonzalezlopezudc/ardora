Can a seabed network report for 90 days?
=========================================

In the first 91 seconds all 512 instruments reached shore. By day 90
every battery-only instrument had run out of energy. To see the loss
as it happens, check the age of the last reading at every site every
20 minutes. A missing reading or one older than four hours leaves a gap.

.. list-table:: Mean outcomes across 30 paired deployments
   :header-rows: 1

   * - Policy
     - Fresh map
     - Events detected
     - Sites offline at day 90
     - Charger input
   * - Battery only
     - 32.37%
     - 12.78%
     - 100%
     - 344.0 MJ
   * - Harvest
     - 68.60%
     - 24.26%
     - 0%
     - 344.0 MJ
   * - Managed
     - 89.33%
     - 33.19%
     - 0%
     - 293.5 MJ

Why does a fresh map miss events?
---------------------------------

Suppose an instrument samples at noon and again at 15:00. A warm front
arriving at 12:30 and leaving at 13:30 passes between measurements.
At 14:00 the noon reading still counts as fresh if it reached shore.
The instrument never observed the front. Even the managed fleet missed
roughly two thirds of the simulated events.

A battery supplies at most 114 J initially. Keeping an instrument awake
at 36 microwatts for 90 days requires about 280 J before sampling or
transmitting. Harvesting replaces part of that energy. The managed policy
also skips alternate collections at low charge, uses a second relay
when advantageous and stops charging vehicles early. The experiment
compares that combination as a whole.

Where the evidence ends
-----------------------

The packet simulation covers one stationary contact in eight isolated
acoustic sectors. Each vehicle needs observations from three anchors
before releasing its data. Disable one anchor in the four-site example
and all four reports stay aboard.

The longer study reuses the measured contact with simulated trips,
energy consumption, losses and interruptions. Only the reduction in final
offline fraction from adding harvesting cleared the simultaneous 95%
bounds across six comparisons. The other differences remain uncertain.
The channel parameters are synthetic.

Run the short experiment
------------------------

After building the release libraries, run from the ARDORA root with a
new output directory.

.. code-block:: bash

   source ./setenv
   python3 tests/maritime/maritime.py observatoryiv --mode release --output /tmp/iv-release

Inspect ``nativeobservatory/sites.csv`` for the individual paths to shore
and ``observatoryiv/runs.csv`` for the three-day comparison. Follow
``showcases/observatoryiv/README.md`` to reproduce the 90-day study.
