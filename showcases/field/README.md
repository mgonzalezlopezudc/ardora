# Four places at sea

Open [replay.html](replay.html) locally to explore all four scenes offline. Use the controls above the map to compare runs. Press Space to pause or resume and the arrow keys to step between events when the page has focus.

The [guide](doc/index.rst) pairs four map videos with 20 Qtenv captures. Use the [capture index](doc/qtenv/events.csv) to stop at the same packets in run 0. In Qtenv, select **Message/Packet Traffic** and use **Ctrl+F5** with **Fast (rare updates)**. The event number is the next event to execute. The [data notes](data/README.md) identify the field measurements and scenario choices.

From the ARDORA root with a release build, run all twelve configurations and compare the measurements with the replay.

```bash
source ./setenv
python3 showcases/field/replay.py --check
```

Add `--results /path/to/new-directory` to retain the raw files. Omit `--check` to refresh the embedded data. Each scenario also runs independently from this directory. For example, use `ardora --release -u Qtenv -i data -f gate.ini -c Confirmed -r 0` to follow the three vessels on the satellite image.

| Scene | INI file | Configurations |
| --- | --- | --- |
| [Monterey Canyon](doc/canyon.rst) | canyon.ini | January, JanuaryWindow, September, SeptemberWindow |
| [Golden Gate](doc/gate.rst) | gate.ini | Confirmed, Unconfirmed |
| [Heron Reef](doc/reef.rst) | reef.ini | Reef, ReefOutage, ReefIsolated |
| [Axial Seamount](doc/axial.rst) | axial.ini | Cable, Backup, Missed |

Keep this directory under `showcases`. The reef and volcano configurations reuse the underwater routing and VDES constellation examples in the same ARDORA checkout.
