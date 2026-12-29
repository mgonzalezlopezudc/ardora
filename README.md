<h1 align="center">
  <img src="images/brand/ARDORA-emblem.svg" width="26%" alt=""><img src="images/brand/ARDORA-wordmark-bioluminescence.svg" width="60%" alt="ARDORA – Maritime Network Simulator">
</h1>

**[Read the ARDORA documentation](https://mgonzalezlopezudc.github.io/ardora/)**

Three temperature readings leave a sensor on the seabed. The buoy at the
surface receives all three. At the shore station, the first and the last
turn up. What happened to the middle one?

Before you change the acoustic modem, check the clock on the buoy. In Step
2 of the tutorial the buoy waits five seconds between transmissions. Give
each reading a two-second lifetime and the middle one expires in the queue.

Start with the [first run](#build-and-run-on-linux) to time the acoustic
crossing. Then use the [tutorial](tutorials/maritime/doc/index.rst) to find
the instant the reading expires. Try a coastal radio or a passing satellite
and see which part of the wait you can change.

In [Race to shore](showcases/warningreplay/README.md), follow a reading
through a buoy's queue and compare four ways to send it. The offline
replay lets you see why a coastal outage can make waiting worthwhile,
and what happens if service never returns.

ARDORA builds as a separate OMNeT++ library against the
[INET Framework](https://github.com/inet-framework/inet).
*Mar de Ardora* is the Galician name for the blue glow of marine
bioluminescence at night.

![A vessel shares terrestrial and satellite links while an underwater sensor reaches shore through a relay and gateway buoy.](showcases/maritime/sea.svg)

**For a presentation**, open [the replay page](showcases/maritime/demo.html)
from a local checkout in a browser with H.264 playback. Three short clips
pair a question with the result of a control run. No simulator is needed
for playback. On GitHub, download the checkout first so the browser can
load the videos alongside the page.

**[Night Watch](showcases/nightwatch/README.md)** lets you switch between
two runs at the same instant. Follow a satellite upload, a ship that
turns during a radio outage and an underwater beam that loses a receiver
in plain sight. [Watch the 33-second preview](showcases/nightwatch/doc/night-watch.mp4)
or open [all three offline](showcases/nightwatch/night-watch.html).

## Choose a question

| Question | Start here | What to measure |
|---|---|---|
| Can you move a collision without moving a modem? | [The Silent Line](showcases/underwater/silentline/doc/index.rst) · [Watch the 36-second film](showcases/underwater/silentline/doc/silent-line.mp4) | Which of nine stations receive both packets as you change the transmit times and payload |
| Can position reports continue during a satellite transfer? | [Shared AIS and VDES radio](showcases/vdes/integrated/doc/index.rst) | Reports transmitted per ship and successful data transfers |
| Can an underwater vehicle find its sampling sites? | [Autonomous survey](tutorials/maritime/doc/autonomous-survey.rst) | True position error at each declared arrival |
| Can three vehicles agree after losing a round of bids? | [Fleet allocation](showcases/maritimecooperation/doc/fleet-autonomy.rst) | Vehicles committing to a task at 3 and 18 s |
| Can a vehicle afford to return? | [Charging and shared docking](showcases/maritimecooperation/doc/energy-shared-dock.rst) | Return time and stored energy at a common end time |
| Will a delayed observation still be useful ashore? | [Seabed-to-shore tutorial](tutorials/maritime/doc/index.rst) | Unique deliveries and record age after the next contact |

When comparing the survey with the fleet experiments, check what each
vehicle knows. The survey controller sees synthetic sensor errors.
Some fleet controllers know their own position exactly and learn about
their neighbours over the acoustic link. A successful docking exchange
models signalling and charging. Mechanical capture, performance at sea
and conformance to a standard each need separate evidence.

## Follow a warning into port

A buoy drifts off station. The port sends a navigational warning, then
withdraws it. At 480 s, what does the ship still believe? Compare
`ConnectedPort` and `MissedCancellation` in the
[A Coruña exercise](showcases/vdes/coruna/doc/index.rst).
Both ships receive the same AIS reports. Only one receives the cancellation.

After the [release build](#build-ardora), run `make check-services` to
exercise the following research profiles. The command also uses `uv` for
the HDF5 import tests. The tests print the directories containing their
simulation logs and measurements.

| Experiment | First comparison |
|---|---|
| [Hydrography and coastal propagation](showcases/maritimecoast/README.md) | Drift from surface currents, water level age and a headland blocking AIS reception |
| [Warnings, route updates and bridge Ethernet](showcases/maritimeservices/README.md) | Missing a cancellation during a shore station change and recovering the current notice |
| [Underwater relay selection](showcases/maritimecarp/README.md) | CARP, depth-based forwarding and flooding with the same acoustic disturbance |
| [Loss of a scheduled contact](showcases/dtncollection/README.md#when-a-relay-loses-its-shore-contact) | Compare early and late withdrawal notices, recovery from a retained bundle and duplicate delivery prevention |
| [Delayed bundle confirmation](showcases/maritimeltp/README.md) | Compare LTP, UDP and TCPCLv4 over an interrupted contact, then trace selective LTP repairs in packet captures |
| [Calling and maritime broadcasts](showcases/maritimeradio/README.md) | Routine DSC calling, NAVTEX text and NAVDAT file reception |
| [Compare VDES measurement records](showcases/maritimecoast/field/README.md) | Matched bursts, disagreement and missing field observations |

The [service audit](audit/phase7-services/README.md) maps the checks to
their sources and identifies remaining gaps. To reproduce the three field
comparisons, follow the [measurement recipes](showcases/maritimecoast/README.md#compare-measured-inputs).

### Optional MIoT integration

To compare polling with CoAP Observe on an acoustic link, follow the
[MIoT exercise](showcases/maritimeiot/README.md).

`make check-miot` uses MIoT's CoAP and SenML implementations. A checkout
with only CoAP can run the text experiments with
`python3 tests/maritime/acoustic_services.py --suite miot --text-only`.
Core builds and `make check-services` run without MIoT. The release
workflow also builds the [pinned codec revision](integrations/miot/revision).
To reproduce it without changing an existing MIoT checkout, run these
commands from ARDORA with the release environment active.

```bash
export MIOT_ROOT="$PWD/out/miot-pinned"
git clone --no-checkout https://github.com/mgonzalezlopezudc/MIoT.git "$MIOT_ROOT"
git -C "$MIOT_ROOT" checkout --detach "$(cat integrations/miot/revision)"
make -C "$MIOT_ROOT" -j4 MODE=release
make check-miot MODE=release
```

## Build and run on Linux

The sensor is 25 m from the buoy. A sound pulse makes that trip in about 17
ms. The first datagram takes more than 200 ms. Build the simulator and look
for the three deliveries that let you check the difference.

A 2D build is enough for the terminal run. If you want the underwater scene
in Step 5, enable the 3D visualizer when building INET. ARDORA uses that
same library for every step.

Build [OMNeT++ 6.5.0](https://github.com/omnetpp/omnetpp/releases/tag/omnetpp-6.5.0)
and [INET 4.8.0](https://github.com/inet-framework/inet/releases/tag/v4.8.0)
once and share them across ARDORA checkouts. If you already have this
pair with INET's release library (`src/libINET.so`), skip to
[Build ARDORA](#build-ardora). You also need Bash, Python 3.11 or later
and OpenSSL 3 development headers.

For a new OMNeT++ installation, unpack the Linux distribution and run
`./install.sh` from its root. The examples below assume you unpacked it
in `~/omnetpp-6.5.0`.

### Prepare INET once

This example enables OpenSceneGraph (OSG) for tutorial Step 5 and the 3D
showcases. It requires OMNeT++ built with OSG support. For 2D only, omit
the `opp_featuretool` command and use a directory such as `inet-4.8.0`
instead of `inet-4.8.0-osg` throughout.

For [live NMEA over UDP](COMPATIBILITY.md), add
`opp_featuretool enable -r NetworkEmulationSupport` before `make`.
The 3D build below leaves network emulation disabled.

```bash
(
    set -e
    source "$HOME/omnetpp-6.5.0/setenv" -q
    git clone --branch v4.8.0 --depth 1 https://github.com/inet-framework/inet.git \
        "$HOME/workspace/inet-4.8.0-osg"
    cd "$HOME/workspace/inet-4.8.0-osg"
    source ./setenv -q
    opp_featuretool enable -r VisualizationOsg
    make -j4 MODE=release
)
```

### Build ARDORA

Clone ARDORA once with `git clone https://github.com/mgonzalezlopezudc/ardora.git`.
In each new Bash shell, start in the ARDORA root. One command loads the
shared OMNeT++ and INET installations above and adds `ardora` to your path.

```bash
source ./setenv && make -j4 MODE=release
```

For other installation paths, set `OMNETPP_ROOT` and `INET_ROOT` before
activation. Already loaded frameworks are also checked against the
supported releases. See [Compatibility](COMPATIBILITY.md) for directory
selection and how to switch builds.

After editing ARDORA C++ or message files, repeat `make -j4 MODE=release`.
For changes to an INI configuration or NED network, rerun the simulation
directly.

### Add a debug build

Native tests default to debug so that OMNeT++ evaluates assertions.
From the same shell in the ARDORA root, build the INET debug library
only if it is missing, then build ARDORA. Both modes can coexist.

```bash
if [ ! -f "$INET_ROOT/src/libINET_dbg.so" ]; then
    make -C "$INET_ROOT" -j4 MODE=debug
fi
make -j4 MODE=debug
```

Use `ardora --debug` for the debug pair and `ardora --release` for the
release pair. The example below uses release.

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

Look for **3** at the end of the line. In `Step1` the sensor sends three
48-byte payloads. You just counted them at the buoy’s application, after
reception and decoding.

Now account for the delay. The crossing takes about 17 ms. What was the
modem doing for the other 189 ms? Use the [acoustic link
exercise](tutorials/maritime/doc/labs.rst) to check your answer.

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
3.13 or newer and the packages in [doc/requirements.txt](doc/requirements.txt).

```bash
source "$HOME/omnetpp-6.5.0/setenv" -q
source "$HOME/workspace/inet-4.8.0-osg/setenv" -q
make docs
```

For a different layout, set `INET_ROOT` to the INET checkout and
`OPP_NEDDOC` to the full path of the IDE distribution's `bin/opp_neddoc`.
The NED reference includes optional modules regardless of the INET features
selected for simulation.

### Preview manual edits

After the first successful `make docs`, run `make preview-manual` and open
`out/preview/html/index.html`. Repeat the command after editing a guide,
tutorial or showcase. Sphinx reads the manual once, then reuses unchanged
pages. The preview links to the NED and C++ references in `out/docs` and
leaves the publication tree untouched.

When only the manual’s existing stylesheets or JavaScript files change in
`doc/_static`, run `make preview-theme` and refresh the browser with its cache
disabled. This updates the preview assets without reading the chapters or
rewriting HTML. Use `make preview-manual` for changes to page content, HTML
templates or the list of assets.

Run `make docs` again after changing the API or before publishing. For a
fresh preview after removing pages or changing theme templates, delete
`out/preview` and rerun `make preview-manual`.

### Publish to GitHub Pages

After a successful `make docs`, review `out/docs/index.html` and run
`make publish-docs` from the ARDORA root. This publishes **everything in
`out/docs/`** to the public `gh-pages` branch on `origin`, including any
local additions. It does not rebuild the site. GitHub Pages serves the
branch root after deployment.

## Go further

Use the [learning map](tutorials/maritime/doc/learning-map.rst) to choose a
model and the [Researcher’s guide](doc/src/researchers-guide/index.rst) to
design a comparison. The [research suite](tests/maritime/README.md) shows
how to reproduce the runs. Check each study’s feature and Python requirements.
For the model assumptions, see the [maritime guide](doc/src/users-guide/ch-maritime.rst).
For implementation details, see the [developer notes](doc/src/developers-guide/ch-maritime.rst).
For protocol coverage and the limits of the latest checks, see the
[conformance baseline](audit/baseline/README.md) and the
[first candidate checks](audit/qualification/README.md). The
[follow-up review](audit/phase-b/README.md) explains the TCPCL shutdown
correction and the [second candidate record](audit/rc2/README.md)
documents its verification. See the [release notes](RELEASES.md) for
the frozen revisions and checksums.

The [Askö field comparison](audit/ocean/calibration/README.md) shows
what the modem logs reveal about delivery and where the measurements
fall short of receiver calibration. [Observatory IX](showcases/observatoryix/README.md)
uses synthetic reports to explore when two persistent witnesses justify
an early warning. [Observatory X](showcases/observatoryx/README.md) follows
the same reports through packet loss, constrained energy and delayed
backhaul. [Observatory XI](showcases/observatoryxi/README.md) tests
how much a short observation history can recover when reports arrive
out of order. See the [acoustic experiments](showcases/acousticsensitivity/README.md)
for the effect of correlated outages and the [contact study](showcases/contactstudy/README.md)
for delivery through a research vessel, terrestrial VDE or satellite VDE.
The [JANUS acquisition protocol](audit/ocean/calibration/janus-field.md)
describes the field measurements needed to validate the receiver.

The [satellite sharing study](audit/coexistence/uncertainty/README.md)
examines how delayed or missing reports affect the decision to share
spectrum with terrestrial users.
To compare all four studies without running the simulator,
[build the offline reader](tests/maritime/research.md#compare-the-recorded-results-offline).

In [Observatory XII](showcases/observatoryxii/README.md), follow three
sensor readings through an underwater relay to a buoy. Changing the
surface path delays the warning even when the shore station receives all
three readings. The [cross-site study](audit/ocean/heldout/README.md)
asks whether acoustic link observations from one campaign can predict
availability in another. The [satellite comparison](audit/coexistence/placement/README.md)
tests which receiver to monitor and how much power to use.

The [reference dataset](audit/reference/README.md) lets you replay three
comparisons with Python alone. See how two satellites sharing a channel
affect terrestrial delivery, how long a recorded acoustic link state helps
predict the next observation, and why restoring coastal service can make
waiting faster than sending a warning over a backup path.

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
