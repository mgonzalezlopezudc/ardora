# Race to shore

Open [warning.html](warning.html) in a browser. The file includes the
artwork, controls and measurements, so you can save it and work offline.

![Site 17 travelling by collector while the coast has reopened](preview.png)

Start at 82 seconds. The collector already has the first reading from
site 17, but shore still needs it. Choose **Coast only** to see how
waiting at the buoy gets that reading to shore sooner. Now change the
coastal radio to the permanent outage and advance to the end. With no
other route allowed, the readings expire and shore never warns.

Select a site and scan to follow its original offer. Jump to a recorded
event by selecting its timestamp, use the previous and next buttons,
or focus the time slider and press the arrow keys, Home or End. The
clock shows simulation time. The comparison rows report elapsed time
since the first sample at 63 s. A diamond marks the instant shore has
evidence from all three sites. The rows show the complete histories
even while the scene is paused at an earlier time.

## Where the records come from

The two cases and four policies use 48 offers from the
[Observatory XIV experiment](../../audit/ocean/xiv/README.md).
Each packet's source and scan identify it within one run. The player
joins buoy admission, gateway choices, handoff and confirmed shore
receipt. Positions and motion between observations illustrate the route.
A handoff to a vessel does not establish when the vessel received it.
The [AIS tracking example](../ais/vesseltracking) supplies an independent
position report at each second for context. That ship is unrelated to
the collector and carries no warning payload.

Check the saved page or regenerate it after a new campaign from the
repository root.

```sh
python3 -m unittest discover -s showcases/warningreplay
python3 showcases/warningreplay/replay.py --check
python3 showcases/warningreplay/replay.py --input audit/ocean/xiv
```

To replace the AIS context from a release build, use the native
`ReliableTracking` configuration and keep run zero.

```sh
source ./setenv
work=$(mktemp -d)
(cd showcases/ais/vesseltracking && ardora --release -u Cmdenv \
    -f omnetpp.ini -c ReliableTracking -r 0 --result-dir="$work")
python3 showcases/warningreplay/replay.py --ais "$work/ReliableTracking-0.csv"
```
