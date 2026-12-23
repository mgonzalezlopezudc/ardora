# Using ARDORA with upstream INET

<a href="README.md"><img align="right" width="128" src="images/brand/ARDORA-emblem.svg" alt="ARDORA home"></a>

ARDORA builds `libARDORA` against a separately built `libINET`. The launcher
uses INET's own runner for its library, NED folders and feature exclusions.
It adds ARDORA's library, images and NED folders. The OMNeT++ project
references a workspace project named `inet`. The [Linux build](README.md#build-and-run-on-linux)
uses the root Makefile.

## Port an existing scenario

Change a maritime import such as `inet.node.ais.AisVessel` to
`ardora.node.ais.AisVessel`. Keep framework imports such as
`inet.node.inet.StandardHost`. Apply the same rule to fully qualified
network names in INI files and header paths under `src/ardora`.
Existing C++ namespaces and module registrations remain in `inet`.
Loading the old maritime fork alongside ARDORA would register classes twice.

ARDORA builds the maritime models together, including OpenSSL-backed
bundle security and TCPCL TLS. Old maritime feature names in the guides
describe model groups from the integrated branch. Only INET's own features
are selectable with `opp_featuretool` in the INET checkout.

* **3D visualization** requires an OMNeT++ installation with OpenSceneGraph.
  Run `opp_featuretool enable -r VisualizationOsg` in INET before building
  both libraries. Without it the 2D and headless demonstrations work,
  but scenarios instantiating the 3D visualizers, including tutorial Step5,
  require a rebuild.
* **Live NMEA over UDP** requires INET's `NetworkEmulationSupport` on Linux.
  The co-simulation scripts and live loopback tests use debug libraries.
  Build both projects with `make MODE=debug` and use `ardora --debug`.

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
in a temporary directory beside its fixture. It defaults to debug, so build
both INET and ARDORA with `make MODE=debug` for the native fixtures.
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
