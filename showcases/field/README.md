# Four places at sea

At Monterey Canyon the modem hears the alert. Why doesn’t the camera take a
picture?

Open [replay.html](replay.html) locally and pause just before the alert
arrives. With the page in focus, press Space to pause or resume and the
arrow keys to step between events. Use the controls above the map to
compare runs in all four scenes offline.

The [illustrated guide (PDF, 25 MB)](Four-places-at-sea.pdf) has one printable comparison per place on pages 3–6. Pages 7–26 walk through the packet exchanges, one Qtenv capture per page.

The [online guide](https://mgonzalezlopezudc.github.io/ardora/showcases/field/doc/) pairs four map videos with the 20 captures. Use the [capture index](doc/qtenv/events.csv) to stop at the same packets in run 0. In Qtenv, select **Message/Packet Traffic** and use **Ctrl+F5** with **Fast (rare updates)**. The event number is the next event to execute. The [data notes](data/README.md) identify the field measurements and scenario choices.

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

To rebuild the PDF after changing the maps, captures or walkthroughs, run `uv run guide.py` from `showcases/field` with the Lato and Liberation fonts installed. The generator reads the captions and tables from the walkthroughs and matches the captures to the event index.

Keep this directory under `showcases`. The reef and volcano configurations reuse the underwater routing and VDES constellation examples in the same ARDORA checkout.
