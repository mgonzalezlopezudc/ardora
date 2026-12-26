# Four places at sea

Open [replay.html](replay.html) locally to explore all four scenes offline. Use the controls above the map to compare runs. Press Space to pause or resume and the arrow keys to step between events when the page has focus.

The [guide](doc/index.rst) pairs four map videos with 20 Qtenv captures. Use the [capture index](doc/qtenv/events.csv) to stop at the same packets in run 0. In Qtenv, select **Message/Packet Traffic** and use **Ctrl+F5** with **Fast (rare updates)**. The event number is the next event to execute. The [data notes](data/README.md) identify the field measurements and scenario choices.

From the ARDORA root with a release build, run all twelve configurations and compare the measurements with the replay.

```bash
source ./setenv
python3 showcases/field/replay.py --check
```

Add `--results /path/to/new-directory` to retain the raw files. Omit `--check` to refresh the embedded data.

For Qtenv, change to `showcases/field`. Monterey Canyon and Heron Reef place the stations on the map. At Axial, the map marks the shared sensor and buoy location beside the satellite network diagram. ARDORA loads these images from `images/maps/field` at the project root. Golden Gate follows the moving vessels and loads its image with `-i data`.

```bash
ardora --release -u Qtenv -f canyon.ini -c JanuaryWindow -r 0
ardora --release -u Qtenv -i data -f gate.ini -c Confirmed -r 0
ardora --release -u Qtenv -f reef.ini -c ReefOutage -r 0
ardora --release -u Qtenv -f axial.ini -c Backup -r 0
```

| Scene | INI file | Configurations |
| --- | --- | --- |
| [Monterey Canyon](doc/canyon.rst) | canyon.ini | January, JanuaryWindow, September, SeptemberWindow |
| [Golden Gate](doc/gate.rst) | gate.ini | Confirmed, Unconfirmed |
| [Heron Reef](doc/reef.rst) | reef.ini | Reef, ReefOutage, ReefIsolated |
| [Axial Seamount](doc/axial.rst) | axial.ini | Cable, Backup, Missed |

Keep this directory under `showcases`. The reef and volcano configurations reuse the underwater routing and VDES constellation examples in the same ARDORA checkout.
