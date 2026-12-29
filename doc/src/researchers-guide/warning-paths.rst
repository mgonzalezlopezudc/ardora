When three deliveries make a late warning
==========================================

At 63 s the first instrument reports a high reading. Two neighbours
follow at 66 s and 69 s. If every reading eventually reaches shore,
how long does it take to raise the alarm?

In Observatory XII the answer changes by nearly half a minute when
the buoy loses its terrestrial link. To find the delay, follow the
evidence that the detector actually receives. Each acoustic observation
travels through an underwater relay to a buoy. The buoy can use a
terrestrial or satellite VHF data exchange (VDE) link, or store the
reading in a bundle for a passing vessel. Shore needs three high
readings at distinct nearby sites within the detector's time window.

.. list-table:: One synthetic event under four service configurations
   :header-rows: 1

   * - Case
     - Delivered
     - Mean age (s)
     - Warning delay (s)
   * - Coast
     - 3 of 3
     - 1.110
     - 7.586
   * - Orbit
     - 3 of 3
     - 31.807
     - 36.000
   * - Vessel
     - 3 of 3
     - 33.000
     - 37.000
   * - Expiry
     - 0 of 3
     - Undefined
     - No warning

Read the two clocks
-------------------

In Coast, the last observation arrives at 70.585841 s. Subtract
69 s to obtain the age of that reading, about 1.586 s. Subtract 63 s
to obtain the warning delay, about 7.586 s. Even instantaneous radio
transmission would leave the six seconds between the first and third
samples. A detector that waits for corroboration incurs that delay
by design.

In Orbit, the satellite carries the first reading. While the terminal
is busy, the buoy hands the next two to the collection service. The
first delivery alone cannot trigger the warning, so the vessel's
shore contact determines when the detector can act. Move the contact
past all three lifetimes in Expiry and there is no arrival from which
to calculate an age. Entering a zero there would make the failed
service appear faster than any successful one.

Reproduce the packet history
-----------------------------

From the repository root with a release build, run the eight controls
and open the two CSV files side by side.

.. code-block:: bash

   source ./setenv
   work=$(mktemp -d)
   make check-observatory-xii MODE=release OUTPUT="$work/xii"
   cat "$work/xii/packets.csv"
   cat "$work/xii/summary.csv"

Match the source and case in the packet history. Times ending in
``_ps`` are picoseconds. Subtract before dividing by 10¹² to keep the
ordering of nearby events. The simulator records the packet paths and
the analysis replays first shore receipts through the warning detector.
In Quiet all three packets arrive, but the third carries a low reading.
This control checks that the alarm depends on the payload.

Interpret the costs
-------------------

Five modems listening throughout the 123 s run at 0.1 W each would
use 61.5 J. The Coast traces integrate to 62.879 J, including the
times when each modem transmits or receives. In Overlap two sources
send nearly together. Energy falls to 62.343 J as fewer packets are
forwarded, and shore loses the warning. Report the missing warning
beside the energy saving. The accounting covers the acoustic modems
with synthetic loads and excludes propulsion and surface radios.

These controls isolate mechanisms in one geometry. To estimate warning
probability, repeat whole events with independent schedules and channel
conditions as described in :doc:`comparisons`. Before transferring
a link model between sites, test its probabilities on separate
measurements. In the ASUNA comparison a model fitted at Werbellin
Lake predicted a 73.8% chance of availability 30 s after an available
link observation. The corresponding frequency at Sesimbra was 2.7%.
Both campaigns used the 18–34 kHz channel. Neither supplies a field
calibration for the JANUS version 4 receiver.

The source distribution includes the native experiment under
``showcases/observatoryxii``, its event tables under ``audit/ocean/xii``
and the cross-site measurement analysis under ``audit/ocean/heldout``.

When a backup path delays a warning
------------------------------------

Observatory XIII adds a second scan at 75, 78 and 81 s. Suppose the
coastal service returns at 74 s. Should the buoy keep the first scan
in its queue or send each reading over the first available path?

With only the coastal service configured, the buoy waits. The third
site reaches shore at 80.773 s, so the warning takes 17.773 s from the
first reading at 63 s. With all three services configured, the first
reading travels by satellite and the other two leave as bundles.
When the coast returns, those readings have already left the queue.
Two newer readings overtake them, but neither supplies the missing
third site. That site's bundle finally arrives at 99 s. The warning now takes
36 seconds despite the same six deliveries.

To see the effect, run the service combinations and interruption cases
in a fresh directory after the release build.

.. code-block:: bash

   source ./setenv
   work=$(mktemp -d)
   make check-observatory-xiii MODE=release OUTPUT="$work/xiii"

Compare ``CoastRestore`` with ``CoastRestoreAlone`` in ``packets.csv``.
Sort by ``receipt_ps`` and count distinct sites as each row arrives.
Then inspect ``SatelliteAlone`` in ``summary.csv``. One receipt leaves
the warning time undefined. Any average over warnings alone will omit
this case, so read it alongside the probability of warning in
``resilience.csv``. Those probabilities weight the eight service
combinations using hypothetical outage rates. The timed recovery cases
answer a separate question about when a path becomes available again.

When should the buoy stop waiting?
----------------------------------

Observatory XIV repeats the coastal recovery with two more policies.
One caps the wait at a fixed interval. The other uses queue age, the
remaining allowance for transmission attempts and past coastal service.
Neither sees the future outage schedule.

.. code-block:: bash

   make check-observatory-xiv MODE=release OUTPUT="$work/xiv"

Find the first scan from site 17 in ``packets.csv`` and follow the same
source and scan through ``choices.csv``. With service restored at 74 s,
the adaptive policy produces a warning after 22.706 s, between the
coast-only result of 17.773 s and the original 36 s. Now compare
``NoCoast``. Both adaptive and original policies warn after 36 s, while
the coast-only buoy runs out of time. A policy that seems fastest among
successful warnings can therefore leave some events unreported.

Open ``showcases/warningreplay/warning.html`` from the checkout to step
through both cases. The clock marks measured events. The moving symbol
between observations illustrates the route, and the separate AIS track
provides vessel context.
