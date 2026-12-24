# Using ARDORA with upstream INET

<a href="README.md"><img align="right" width="128" src="images/brand/ARDORA-emblem.svg" alt="ARDORA home"></a>

The supported pair is **OMNeT++ 6.5.0 and INET 4.8.0**. ARDORA builds
`libARDORA` against a separately built `libINET`. The launcher
uses INET's own runner for its library, NED folders and feature exclusions.
It adds ARDORA's library, images and NED folders. The OMNeT++ project
references a workspace project named `inet`. The [Linux build](README.md#build-and-run-on-linux)
uses the root Makefile.

## Reuse a build

Keep INET's source tree, generated headers, NED files and libraries
together. Use the same tree for compilation and simulation.

From the ARDORA root, `source ./setenv` uses `OMNETPP_ROOT` and `INET_ROOT`
if set, and recognizes environments loaded by the upstream scripts. In a
fresh shell it uses `~/omnetpp-6.5.0` and `~/workspace/inet-4.8.0-osg`.
If the latter directory is absent, it looks for `~/workspace/inet-4.8.0`.
For installations under `/opt`, use these overrides in a new Bash shell.

```bash
export OMNETPP_ROOT=/opt/omnetpp-6.5.0
export INET_ROOT=/opt/inet-4.8.0
source ./setenv
```

Activation checks version metadata and the Git commit of each checkout.
Development commits can report the same version as a release. If a check
fails, correct the paths before building. For unpacked releases without
Git history, only the version and build files can be checked.

Check the selected tools and libraries from the ARDORA root.

```bash
command -v opp_run_release opp_run_dbg inet ardora
ls "$INET_ROOT/src"/libINET*.so
grep '^WITH_OSG ' "$(opp_configfilepath)"
grep '^#define INET_WITH_VISUALIZATIONOSG' "$INET_ROOT/src/inet/features.h"
```

`libINET.so` serves release runs and `libINET_dbg.so` serves debug runs.
For 3D, expect `WITH_OSG = yes` in OMNeT++ and a definition of
`INET_WITH_VISUALIZATIONOSG` in INET. If you have several INET trees,
check which library the release launcher will load.

```bash
LD_LIBRARY_PATH="$INET_ROOT/src${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    ldd src/libARDORA.so | grep libINET
```

Expect a path under `$INET_ROOT/src`. For debug, inspect `src/libARDORA_dbg.so`.
When switching between built INET trees, clean the affected ARDORA mode
before rebuilding it, for example with `make clean MODE=release` followed
by `make -j4 MODE=release`. If you change the compiler, OMNeT++ installation
or INET features, rebuild INET first.

## Choose INET features

ARDORA builds the maritime models together, including OpenSSL-backed
bundle security and TCPCL TLS. Old maritime feature names in the guides
describe model groups from the integrated branch. Only INET's own features
are selectable with `opp_featuretool` in the INET checkout.

* **3D visualization** requires OMNeT++ with OpenSceneGraph and INET with
  `VisualizationOsg`. The Linux build enables it for tutorial Step 5 and
  the 3D showcases. Even a Cmdenv run needs this feature if the scenario
  instantiates a 3D visualizer.
* **Live NMEA over UDP** requires INET's `NetworkEmulationSupport` on
  Linux. Run `opp_featuretool enable -r NetworkEmulationSupport` in INET
  before building. The co-simulation scripts and live loopback tests use
  debug libraries. Build both projects with `MODE=debug`.

## Port an existing scenario

Change a maritime import such as `inet.node.ais.AisVessel` to
`ardora.node.ais.AisVessel`. Keep framework imports such as
`inet.node.inet.StandardHost`. Apply the same rule to fully qualified
network names in INI files and header paths under `src/ardora`.
Existing C++ namespaces and module registrations remain in `inet`.
Loading the old maritime fork alongside ARDORA would register classes twice.

## Changes at the framework boundary

| Area | Behavior with upstream INET |
|---|---|
| Imported acoustic spectra | ARDORA overrides reception power to integrate channel samples within ten frequency cells. Center-frequency mode delegates to INET. |
| Underwater tracks | [MarineTraceMobility](https://mgonzalezlopezudc.github.io/ardora/ned/ardora.mobility.single.MarineTraceMobility.html) extends INET's BonnMotion reader. It initializes depth and segment velocity before the first notification and stops at the last waypoint. |
| Chart icons | [VesselTrackMobility](https://mgonzalezlopezudc.github.io/ardora/ned/ardora.mobility.single.VesselTrackMobility.html) extends GNSS playback with optional heading rotation on equirectangular charts. This option is local to vessel tracks. |
| Scalar noise | The default AIS medium restores zero power when all in-band interferers have ended and background noise is disabled. Other media and configurations with background noise retain upstream scalar arithmetic. The fork used a broader rounding correction. |
| Error handling | Radio teardown after interrupted initialization and external UDP socket cleanup follow upstream behavior. The fork's cleanup fixes are absent. |
| Qtenv inspection | The fork's conversions for inspecting arrival and listening fields through interface pointers are absent. Inspecting those objects may fail. |

## Verification commands

From the ARDORA root with all three environments loaded, run the replay
comparisons and selected native fixtures. The test runner builds each probe
in a temporary directory beside its fixture. It defaults to debug, so
ensure the debug libraries are available for the native fixtures.
Use `MODE=release tests/run-test …` for a separate release check. OMNeT++
omits `ASSERT` expressions in release.

```bash
make check
tests/run-test tests/module/ImportedAcousticSpectrum_1.test tests/module/ImportedAcousticMobile_1.test
python3 tests/maritime/maritime.py select
# With VisualizationOsg enabled
python3 tests/maritime/maritime.py tutorial integration
```

## Source history

The filtered history starts after INET commit `781649630ed12f7d49b526ce4fb6436bd2f8d441`
and ends at maritime revision `ef94929e863362c38c09483343cd15b94ec61b4e`.
It retains maritime paths, authors, dates, messages and merges. Commit IDs
changed during filtering. Framework files, framework-only tests and INET
CI infrastructure were excluded. Historical commits depend on their original
INET context. Plans, evidence records and release notes describe that context.
The standalone build starts with the extraction changes on top of that history.

The showcase media directories contain maritime figures from
[the maritime media branch](https://github.com/mgonzalezlopezudc/media/tree/acdf7f03aa1c616098166e895530da2b239fdd09).
The full INET manual builder and baseline stores remain external.
