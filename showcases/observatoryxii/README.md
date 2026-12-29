# Observatory XII · Will the warning reach shore?

A buoy accepts three high readings, and the collection vessel takes all three
aboard. Should the shore station issue a warning? In the `Expiry` run it never
sees a reading. Trace the same observations through the [native network](WarningNetwork.ned)
and the [shore detector](../observatoryxi/model.py) to see where each warning
becomes possible. The [results](../../audit/ocean/xii/README.md) include a
second failure in which even the buoy sees nothing.

## Run the experiment

From an ARDORA checkout with the [matched libraries](../../README.md#build-ardora)
built, use Python 3.11 or later. Each campaign needs a new directory.

~~~bash
source ./setenv
work=$(mktemp -d)
study=showcases/observatoryxii
python3 -m unittest discover -s "$study"
python3 "$study/run.py" "$work/release" --mode release
for file in packets.csv summary.csv; do
    cmp "$work/release/$file" "audit/ocean/xii/$file"
done
~~~

For a second build, repeat the run with `"$work/debug" --mode debug` and
compare both CSV files. Each of the eight configurations uses run 0, seed 0,
no warmup and a 123 s time limit. The [runner](run.py) records library and
input hashes in `environment.json` and the command, effective configuration
and event count of each checked run in `runs.json`. A failed run keeps its
log. The two campaign tables are written only after all checks pass.

## Follow one report

The [configuration](omnetpp.ini) adds two sensors to the [contact study](../contactstudy/README.md).
Three independent modems send at 63, 66 and 69 s from depths of 5 m. The
middle sensor lies at the origin in the horizontal plane, flanked by two
neighbours 10 m away. All three send via the same autonomous underwater
vehicle (AUV), which forwards IP packets to a buoy at (300, 0) m. Starting
at (87, 50) m, the AUV travels east at 1 m/s, reaching (150, 50) m at the
first transmission. This prescribed track isolates relay geometry. It has
no navigation controller or propulsion model.

1. In `Orbit/Orbit.csv`, find source 42. Its 33 bytes encode a version,
   source, sequence, nanosecond creation time, payload length and
   `HIGH000042`. Follow the unchanged bytes through admission and handoff
   to the first shore receipt. Compare the receipt with the later
   completion of the satellite request.
2. Follow sources 43 and 44 in `Orbit/Orbit-dtn.csv`. The two recorders
   share the gateway history, but each sees a different sink. The gateway
   uses the ready services of the contact study. Closing the coast path
   leaves satellite VDE and delay-tolerant networking (DTN) available
   initially. When only DTN is ready, the buoy submits a BPv7 bundle.
   The collector exchanges bundles over scheduled Ethernet contacts
   representing the two legs of the voyage.
3. In `packets.csv`, compare the three receipt times in picoseconds.
   The runner verifies the bytes and one receipt per delivered identity
   across both sinks, then passes only received high flags to Observatory
   XI's reconstruction rule in arrival order. The three IDs map to
   neighbouring grid cells 9, 10 and 17. All belong to frame zero in
   XI's 20-minute calendar. The adapter converts seconds to fractional
   minutes so the detector can time the warning at the third receipt.
   In `Quiet`, the last payload is `LOW_000044`, which leaves only two
   qualifying sites.

OMNeT++ models the communication path. Detection runs afterwards, with no
feedback to the network. The three programmed samples exercise XI's
three-site rule. A single frame cannot test reconstruction across frames,
a second warning after the quiet period, or sensitivity to real ocean events.
