# Using ARDORA with upstream INET

<a href="README.md"><img align="right" width="128" src="images/brand/ARDORA-emblem.svg" alt="ARDORA home"></a>

You can receive all three packets in the first experiment and still be
missing a library feature you need for Step 5. The first run uses a
terminal. The last one builds a 3D scene, even if you launch it from that
same terminal.

For the first acoustic link, use **OMNeT++ 6.5.0 and INET 4.8.0**.
You can reuse that pair across checkouts. Choose the optional features
before following the [Linux build](README.md#build-and-run-on-linux).

| Which experiment are you running? | What does it need? |
| --- | --- |
| The first seabed sensor and buoy | A release build of INET and ARDORA. Cmdenv runs it from a terminal. |
| Observatory XIV | Stock INET 4.8.0 and the development ARDORA build. The saved replay needs only a browser. |
| Private blocks in fragments | Development ARDORA, with bounded BPv7 reassembly enabled. Secured fragments remain outside the profile. |
| A dive in 3D or the last tutorial step | OpenSceneGraph in OMNeT++ and `VisualizationOsg` in INET, even if you run the network in Cmdenv. |
| A chart plotter receiving live NMEA sentences over UDP | A Linux build with `NetworkEmulationSupport`. The live loopback tests also need debug libraries. |

## How the two libraries work together

The INET runner loads `libINET` and selects the network description
(NED) folders and feature exclusions. The `ardora` launcher adds
`libARDORA`, ARDORA's NED folders and its images. The OMNeT++ project
refers to a workspace project called `inet`. A simulation therefore
depends on both the library you built against and the model files
you select when you run it.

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

The INET library path should start with `$INET_ROOT/src`. For a debug build,
check `src/libARDORA_dbg.so` instead.

If you switch to another INET build, clean and rebuild ARDORA in the mode you
use. For release mode, run `make clean MODE=release` followed by `make -j4
MODE=release`. Rebuild INET first if you changed the compiler, OMNeT++
installation or INET features.

## Choose INET features

A network can instantiate a visualizer even when nobody opens a
window. If Step 1 runs and Step 5 fails to find a visualizer, check
the two OSG settings above. Enable `VisualizationOsg` in INET and
rebuild with an OSG-capable OMNeT++.

For live NMEA, run `opp_featuretool enable -r NetworkEmulationSupport`
in INET before building. Use `MODE=debug` in both projects for the
co-simulation scripts and loopback tests.

When this feature is enabled, the launcher adds `integrations/aisnmea` to
the NED path. The two live networks use `AisNmeaLiveUdp`, a subclass of
INET 4.8.0's `ExtLowerUdp`. In this release a close request removes the
scheduler callback but leaves the Linux UDP descriptor open. The subclass
closes it after deregistration and releases any remaining sockets on
teardown. This keeps the port available to the next run in the same process.
Recheck descriptor ownership when upgrading INET.

ARDORA builds the maritime models together, including OpenSSL-backed
bundle security and TCPCL TLS. An older paper may name individual
maritime features. These refer to groups in the integrated branch.
Use `opp_featuretool` in the INET checkout for INET features only.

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
