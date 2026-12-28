49. A complete maritime monitoring mission
==========================================

.. image:: ../chapter-art/users-guide/monitoring-mission.webp
   :class: chapter-art
   :width: 100%
   :alt: A fixed probe and a passing survey vehicle share a buoy that can relay readings to a coastal laboratory.

A coastal laboratory has one instrument on the seabed and another
on a passing vehicle. Both send measurements to a buoy. The laboratory
already has acoustic and optical modems at the fixed instrument and
the buoy. Should it use light for the first three reports when the
beam is aligned, or send all four by sound?

Write down your prediction for the battery and for the display at
shore. If light saves a second on the way to the buoy, mark where
you expect to find that second when the operator sees the reading.

Agree on the service before choosing a link
---------------------------------------------

Use this design brief for a 34 s trial. The thresholds are classroom
choices. You can apply them to the recorded results without changing
the operation of the sink.

* **Coverage.** Shore must receive four distinct readings from each
  source. For this trial coverage means hearing both instruments
  throughout their sampling schedules. A spatial coverage map would
  require many more positions.
* **Freshness.** Each instrument must supply at least 1.5 s of display
  time with a reading less than 10 s old during the trial. Time before
  its first receipt earns no credit. Keep the two displays separate.
* **Energy.** The fixed instrument has a budget of 8 J for its
  underwater radios. Report the vehicle and buoy expenditures too.

Draw the two paths. The fixed sensor (101) samples at 1, 5, 9 and
13 s. The vehicle (202) samples at 2.5, 7, 11.5 and 16 s. In both
runs the vehicle uses sound. In ``AcousticOnlyDtnPass`` the sensor
does too. In ``HybridDtnPass`` its optical window closes at 10 s,
so only the first three readings travel by light. **Both runs
keep the optical equipment powered.** The acoustic control moves
the optical window outside the trial. It cannot tell us how much
energy removing the optical hardware would save.

.. figure:: /showcases/maritimecapstone/doc/collection.svg
   :width: 100%
   :alt: Two sources feed the buoy. A contact beginning at 18 seconds drains eight queued readings half a second apart.

   Mark the buoy's first opportunity to send to shore. If all eight
   records are waiting at 18 s, how soon can the eighth leave?

The buoy stores bundles until a contact opens at 18 s and closes at
28 s. It submits one every 0.5 s. Seven gaps separate eight starts,
so the last can leave at 21.5 s. An earlier arrival at the buoy could
still change the order in the queue. Check each sample at shore.

Collect the evidence
--------------------

Start at the repository root with the release build. Keep the runs
separate. The first command inside the loop runs the mission. The
next two read the shore count and convert mean power in watts to
energy in joules. The last prints sampling time, receipt time and
delay in seconds for each reading.

.. code-block:: bash

   source ./setenv
   cd showcases/maritimecapstone
   runs=$(mktemp -d)
   for c in AcousticOnlyDtnPass HybridDtnPass; do
       echo "$c"
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs/$c" || break
       grep 'shore.app\[1\] unique ' "$runs/$c"/*.sca
       awk '$1=="scalar" && $3=="powerConsumption:timeavg" &&
            $2 ~ /energyStorage$/ {print $2,34*$4}' "$runs/$c"/*.sca
       awk '$1=="vector" && $3=="MaritimeCapstoneNetwork.shore.app[1]" &&
            $4=="observationDelay:vector" {id=$2}
            id!="" && $1==id {print $3-$4,$3,$4}' "$runs/$c"/*.vec
   done

The vector uses event number, time and value after the vector ID.
Subtract delay from receipt time to recover sampling time. Match
the result to the nearest scheduled sample, allowing for rounding.
The two schedules are disjoint here. If the instruments could sample
at the same instant, you would need source and sequence identifiers.
An aggregate ``unique = 8`` alone cannot establish the split.

Reconstruct the two displays
-----------------------------

.. list-table:: Release run 0, same receipt times in both configurations, rounded to milliseconds
   :header-rows: 1

   * - Source
     - Sample (s)
     - Receipt (s)
     - Age at receipt (s)
   * - Fixed
     - 1
     - 18.000
     - 17.000
   * - Vehicle
     - 2.5
     - 18.500
     - 16.000
   * - Fixed
     - 5
     - 19.000
     - 14.000
   * - Vehicle
     - 7
     - 19.500
     - 12.500
   * - Fixed
     - 9
     - 20.000
     - 11.000
   * - Vehicle
     - 11.5
     - 20.500
     - 9.000
   * - Fixed
     - 13
     - 21.000
     - 8.000
   * - Vehicle
     - 16
     - 21.500
     - 5.500

For a sample taken at time :math:`g` and received at :math:`r`, shade
the interval from :math:`r` to :math:`\min(g+10,34)` if the end lies
after the start. Combine overlapping intervals for each source before
adding their lengths. Use the full timestamps for the calculation.

Only the final fixed reading earns credit. It arrives at 21.00001181 s
and turns ten seconds old at 23 s, giving almost **2 s**. The vehicle
earns almost 1 s from the sample at 11.5 s and almost 4.5 s from the
sample at 16 s. There is a tiny gap between the first expiry at 21.5 s
and the next receipt at 21.50001173 s. Both designs therefore meet
the freshness requirement with the same **approximately 5.5 s** for
the vehicle. The sink's own 30 s age limit lets older readings arrive
for archival use.

Decide when to use light
------------------------

.. list-table:: Underwater radio energy over 34 s, including idle listening
   :header-rows: 1

   * - Design
     - Fixed (J)
     - Vehicle (J)
     - Buoy (J)
   * - All reports by sound
     - 12.31
     - 10.58
     - 5.38
   * - Hybrid
     - 7.01
     - 10.47
     - 3.79

For example, the hybrid sensor averages 0.206294 W. Multiplication by
34 s gives 7.014 J. Its saving of about 5.30 J is roughly 43% of
the acoustic control’s consumption. Even the vehicle sees a small
change because it shares the acoustic channel. Inspect the radio
state times in the :doc:`two-source showcase
</showcases/maritimecapstone/doc/index>` before assigning the entire
difference to transmission. The accounts exclude propulsion and the
shore link.

**Check the buoy separately.** Its hybrid total is below the 5.10 J
that two idle receivers would draw in 34 s at 0.05 W and 0.10 W.
As in :doc:`Chapter 3 <at-sea>`, the optical receiver draws only 5 mW in the
busy state. From the same shell, repeat both runs with a 50 mW
draw for both busy and idle time. Save these results separately.

.. code-block:: bash

   for c in AcousticOnlyDtnPass HybridDtnPass; do
       echo "$c"
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs/$c-matched" \
           '--*.buoy.wlan[0].radio.energyConsumer.receiverBusyPowerConsumption=50mW' || break
       awk '$1=="scalar" && $3=="powerConsumption:timeavg" &&
            $2 ~ /energyStorage$/ {print $2,34*$4,"J"}' "$runs/$c-matched"/*.sca
       grep 'shore.app\[1\] unique ' "$runs/$c-matched"/*.sca
   done

The hybrid buoy now uses **5.28 J**, close to the acoustic control's
**5.38 J**. The sensor and vehicle totals stay the same, and shore
still receives all eight readings. The choice of link for the fixed
sensor therefore holds even when the buoy saves very little.

**Choose the hybrid design for this trial.** Only it meets the fixed
instrument's energy target. Both deliver four readings per source.
The time saved underwater becomes extra waiting at the buoy, so
neither display gains a second of freshness.

Now raise the fixed display requirement to 3 s. Both designs fail.
With the last fixed sample expiring at 23 s, it must reach shore by
20 s to provide those three seconds on its own. Advancing the contact
by exactly one second would still leave the small transport delay.
Test an earlier opportunity or a different queue order and recheck
the vehicle's display. Moving one reading forward can move another back.

Defend the recommendation
--------------------------

Submit your diagram, first prediction, configuration names, revision,
commands, per-source timelines and energy calculation. Include one
case in which you would withdraw the recommendation. For example,
if alignment never permits optical transmission and every send falls
back to sound, the acoustic control suggests the 8 J budget is at risk.
A failed optical attempt before fallback could cost still more.

Before taking the design to sea, measure optical availability along
the actual track, radio power in each state and the distribution of
contact times. Use :doc:`Chapter 47 <measured-links>` to match each observation
to a model quantity. Then repeat the comparison across visits using
the same tracks and contacts for both designs.

Return to the first question in :doc:`Chapter 1 <network-at-sea>`. What did the
operator know, and when? You can now answer with the history of a
particular reading, identify the part of its journey that used the
battery and explain which change could get it to shore sooner.

Where the design goes next
----------------------------

This concludes the fundamentals. Check the service calculation in
:doc:`Appendix J <../appendices/j>`. In :doc:`the harbour study
<../systems/50>` we put a vessel back in motion and ask which parts
of its track a coast station can reconstruct. If you are developing a
protocol, start with :doc:`the architecture <../development/60>` and
take the comparison method with you.
