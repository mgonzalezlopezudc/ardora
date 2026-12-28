# Last Light

[Follow the experiment in Qtenv with annotated stops and captures](../doc/pass.rst).

A ship has one salinity reading to report while a satellite moves overhead.
The runs differ only in when the reading is generated, at 64 s or 119 s.
Both use the same satellite schedule, trajectory, random seed and ground
contact. Can a reading created just before the schedule ends still get out?

The ship first acquires the satellite's advertised schedule at 62.391668158 s.
Its bulletin is valid in [60, 120) s. The gateway submits the reading to
VDE-SAT, which needs access and an allocated uplink. The satellite receiver
hands accepted observations to a modeled two-second ground path. The ground
relay stores a bundle until its separate contact with shore opens at 110 s.

| Observation | Early | Late |
| --- | ---: | ---: |
| Reading generated (s) | 64 | 119 |
| Submitted to VDE-SAT (s) | 64.00000709 | 119.00000709 |
| Access request begins (s) | 76.8 | 119.066666667 |
| Data uplink begins (s) | 94.4 | — |
| Satellite application receives it (s) | 94.420662101 | — |
| Ground relay accepts bundle (s) | 96.420669191 | — |
| VDE-SAT outcome | success at 101.191668064 s | interrupted at 120 s |
| Unique shore deliveries by 160 s | 1 | 0 |

The ship asks for access in both runs. In the late run the satellite hears the request
at 119.068668146 s. The schedule expires before the ship sends its reading.
In the early run the sender gets confirmation of satellite delivery almost
nine seconds before the shore application receives the reading.

From this directory, activate a compatible ARDORA environment and run the script.

```sh
python3 trace.py          # regenerate trace.json from two fresh release runs
python3 trace.py --check  # compare fresh results with the saved trace
```

The script uses `ardora` on PATH, run 0, and a fresh temporary result directory
for each run. It checks termination, key counts, schedule changes and events.
For this trace, OMNeT++ 6.5.0 and INET 4.8 were used. The scenario inherits
`ConstellationObservation` in `showcases/vdes/constellation/omnetpp.ini` and
uses `VdesConstellationDtn`, `VdeSatMac`, `MarineVdeSatReceiver`, and the
bundle relay and shore sink. The JSON event times come from simulation events
or recorded vectors. Track and contact points come from the configuration.

The satellite follows a prescribed line in Earth-centred, Earth-fixed
coordinates. The advertised schedule ends at 120 s while the satellite
is still overhead.
A second satellite and ship exist in the inherited network but do not deliver
this observation in the 160 s measurement window. This single pair of runs
cannot estimate coverage or reliability.
