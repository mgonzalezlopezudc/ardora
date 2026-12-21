<h1 align="center">
  <img src="images/maritime/svg/ARDORA-emblem.svg" width="26%" alt=""><img src="images/maritime/svg/ARDORA-wordmark-bioluminescence.svg" width="60%" alt="ARDORA – Maritime Network Simulator">
</h1>

**[Read the ARDORA documentation](https://mgonzalezlopezudc.github.io/ardora/)**

ARDORA models communications at sea with OMNeT++ and the
[INET Framework](https://github.com/inet-framework/inet). It builds as a
separate shared library. Use it to ask how a radio schedule,
missed acoustic message or intermittent contact changes what a vessel,
underwater vehicle or shore station can do.

ARDORA takes its name from Mar de Ardora, the natural marine bioluminescence phenomenon deeply rooted in Galician seafaring culture. Mar de Ardora is the Galician name for the marine bioluminescence phenomenon in which the ocean glows blue at night. The name reflects the project's origins and its mission to simulate the interconnected maritime world.

![A vessel shares terrestrial and satellite links while an underwater sensor reaches shore through a relay and gateway buoy.](showcases/maritime/sea.svg)

**For a presentation**, open [the replay page](showcases/maritime/demo.html)
from a local checkout in a browser with H.264 playback. Three short clips
pair a question with the result of a control run. No simulator is needed
for playback. On GitHub, download the checkout first so the browser can
load the videos alongside the page.

## Choose a question

| Question | Start here | What to measure |
|---|---|---|
| Can position reports continue during a satellite transfer? | [Shared AIS and VDES radio](showcases/vdes/integrated/doc/index.rst) | Reports transmitted per ship and successful data transfers |
| Can an underwater vehicle find its sampling sites? | [Autonomous survey](tutorials/maritime/doc/autonomous-survey.rst) | True position error at each declared arrival |
| Can three vehicles agree after losing a round of bids? | [Fleet allocation](showcases/maritimecooperation/doc/fleet-autonomy.rst) | Vehicles committing to a task at 3 and 18 s |
| Can a vehicle afford to return? | [Charging and shared docking](showcases/maritimecooperation/doc/energy-shared-dock.rst) | Return time and stored energy at a common end time |
| Will a delayed observation still be useful ashore? | [Seabed-to-shore tutorial](tutorials/maritime/doc/index.rst) | Unique deliveries and record age after the next contact |

These are simulated experiments. The survey uses synthetic sensor errors.
Some fleet controllers know their own position exactly while peer reports
travel over the acoustic channel. Docking models messages and electrical
power, with mechanical capture omitted. The examples establish outcomes
for their configurations. Field performance and standards conformance
require separate validation.

## Build and run on Linux

Use Bash, OMNeT++ 6.5.0, Python 3.11 or later and OpenSSL development
headers for the bundle and TCP convergence layer models. Start in the
parent directory of the two projects. The INET revision below pins the
upstream APIs used by ARDORA. No patches or submodules are required.

```bash
source "$HOME/omnetpp/setenv" -q
git clone https://github.com/inet-framework/inet.git
git clone https://github.com/mgonzalezlopezudc/ardora.git
cd inet
git checkout fc85ff93b4e1494ed26a991b52deb6c7ee2b463c
source ./setenv -q
make makefiles
make -j4 MODE=release
cd ../ardora
source ./setenv
make -j4 MODE=release
```

In a new shell, source OMNeT++, then INET's `setenv`, then ARDORA's
`setenv`. The latter adds `ardora` to your path. For a different directory
layout, point `INET_ROOT` at the built INET checkout. Use the same build
mode in both projects. See [Compatibility](COMPATIBILITY.md) for 3D
visualization, live UDP, native tests and differences from the old branch.

### Confirm the first delivery

Run this from the checkout root. The subshell keeps the working directory
unchanged and prints the path to the saved results.

```bash
(
    cd tutorials/maritime || exit 1
    results=$(mktemp -d) || exit 1
    echo "$results"
    ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results" || exit 1
    grep -F 'buoy.app[0] packetReceived:count ' "$results"/*.sca
)
```

Expect a count of **3**. The seabed sensor sends three 48-byte datagrams
to a buoy 25 m away. To investigate a missing delivery, start with the
[acoustic link exercise](tutorials/maritime/doc/labs.rst).

### Reproduce the three replays

From the same shell, run the six simulations behind the comparisons.
The runner uses the Python standard library and the checkers in this
checkout. Keep Python assertions enabled.

```bash
python3 showcases/maritime/run_demo.py
```

| Comparison | Expected observation |
|---|---|
| `IntegratedVdes`, runs 0 and 1 | Successful VDE requests drop from 3 to 0. Each ship transmits 18 AIS reports in both runs. |
| `FleetTaskNominal` and `FleetTaskRecovery` | At 3 s the two runs have 3 and 0 commitments. At 18 s both have 3. |
| `EnergyMissionUnaware` and `EnergyMission` | Skipping the dock drains the battery. Charging first enables return at 32.855 s. At 40 s, 16.624 J remain. |

Each run writes a log, scalars and vectors below the printed temporary
directory. Save that directory and the output of `git rev-parse HEAD`
with your results. Two cases report unused settings. The satellite
topology sets ship and shore coordinates in
[VdesSatelliteHarbor.ned](examples/vdes/VdesSatelliteHarbor.ned), overriding
four general position settings. The recovery case replaces fixed noise
with scheduled noise, leaving the constant noise power unused.

## Build the documentation

Run `make docs` from the ARDORA root to generate the guides, tutorials,
showcases, migration notes and API references. Open `out/docs/index.html`
in a browser. Each build replaces the contents of `out/docs`.

On Linux, install `uv`, Doxygen and Graphviz (`dot`). Use the full OMNeT++
6.5.0 distribution with the IDE and a graphical display for `opp_neddoc`.
The build reads INET sources from `../inet` by default. Neither simulator
library needs to be compiled. The first run uses `uv` to obtain Python
3.12 or newer and the packages in [doc/requirements.txt](doc/requirements.txt).

```bash
source "$HOME/omnetpp-6.5.0/setenv" -q
make docs
```

For a different layout, set `INET_ROOT` to the INET checkout and
`OPP_NEDDOC` to the full path of the IDE distribution's `bin/opp_neddoc`.
The NED reference includes optional modules regardless of the INET features
selected for simulation.

### Publish to GitHub Pages

After a successful `make docs`, review `out/docs/index.html` and run
`make publish-docs` from the ARDORA root. This publishes **everything in
`out/docs/`** to the public `gh-pages` branch on `origin`, including any
local additions. It does not rebuild the site. GitHub Pages serves the
branch root after deployment.

## Go further

Use the [learning map](tutorials/maritime/doc/learning-map.rst) to select a
model, the [Researcher’s guide](doc/src/researchers-guide/index.rst) to design a comparison
and the [research suite](tests/maritime/README.md) to reproduce
complete comparisons. Additional studies have their own feature and Python
requirements. Start with the [maritime guide](doc/src/users-guide/ch-maritime.rst)
or [developer notes](doc/src/developers-guide/ch-maritime.rst).

To contribute a model or review a result, start with the
[contributor’s guide](doc/project/README.md). Run `make check-project` to
check local evidence links and NED package boundaries without a simulator.

## Origins and licensing

ARDORA preserves the maritime contributions from
[Miguel González-López’s INET branch](https://github.com/mgonzalezlopezudc/inet/tree/ef94929e863362c38c09483343cd15b94ec61b4e).
The model sources carry [LGPL-3.0-or-later](https://www.gnu.org/licenses/lgpl-3.0.html)
notices. Retain the individual file notices and the bundled
[JSON library license](src/ardora/physicallayer/wireless/acousticimport/vendor/nlohmann/LICENSE.MIT).
See [INET credits](https://github.com/inet-framework/inet/blob/master/CREDITS.md) for the underlying framework.
