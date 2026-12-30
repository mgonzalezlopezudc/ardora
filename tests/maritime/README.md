# Maritime regression suite

<a href="../../README.md"><img align="right" width="128" src="../../images/brand/ARDORA-emblem.svg" alt="ARDORA home"></a>

All three tutorial packets reach the buoy. Now take 16.7 ms off each
arrival. The count still passes, but you’ve lost the entire trip through 25
m of water.

Check the mean delay against **205.5 ms**. At 1,500 m/s the path adds 16.7
ms to the 188.8 ms it takes to send the frame.

Start with that one link, then check delivery across the gateway. The [research extension](research.md) varies the distance, sound speed and receiver threshold to show which part of the prediction changes. It also covers paired comparisons, profiling, dataset provenance and the model maturity dashboard.

To examine a complete warning, use the
[interactive packet replay](../../showcases/warningreplay/README.md).
The [waiting study](../../showcases/observatoryxiv/README.md) explains
how to regenerate the same offers and gateway choices. To measure
simulation costs on repeated workloads, see the
[fleet benchmark](../../audit/performance/fleet/README.md).

## Check the first two networks

For the tutorial and multi-hop delivery checks, use [INET 4.8.0 with OpenSceneGraph](../../README.md#prepare-inet-once). Start in the ARDORA root. If you installed the frameworks elsewhere, [select those paths](../../COMPATIBILITY.md#reuse-a-build) before activation.

```bash
source ./setenv && make -j4 MODE=release && \
    python3 tests/maritime/maritime.py tutorial integration --mode release
```

Open the output directory printed by the runner. To choose the location in advance, pass `--output /path/to/new-directory`.

1. Find the completed simulation in `runs.json`. Its directory contains the command, Cmdenv log, scalars, vectors and CSV-R export.
2. Compare the receiver count and mean delay with the calculation above. If they differ, check the selected configuration and the recorded event times.
3. Before comparing runs from different machines, inspect `environment.json` for the revision, local changes, requested mode and SHA-256 digests of both shared libraries.

The scripts invoked by `extensions` and `python` keep their own logs and file conventions.

## Learning path

| Study | Required model features and inputs | Expected evidence |
|---|---|---|
| [Acoustic tutorial](../../tutorials/maritime/doc/index.rst) | Steps 1–4 work in 2D. Step 5 and the full suite require INET's `VisualizationOsg`. | Three Step1 deliveries, mean delay approximately 0.2055 s, then all 12 tutorial configurations and controls checked by the driver. |
| [Position fusion](../../showcases/underwaterranging/FUSION.md) and [waypoint navigation](../../showcases/underwaterranging/WAYPOINT-NAVIGATION.md) | ARDORA's acoustic ranging and routing models, NumPy, supplied route and anchor geometry. | 171 runs across four checked studies. Compare pose error, uncertainty, requests and mission outcomes. |
| [Fleet autonomy](../../showcases/maritimecooperation/FLEET-AUTONOMY.md) and [adaptive docking](../../showcases/maritimecooperation/ADAPTIVE-RELIABLE-DOCK.md) | ARDORA's cooperative networking, acoustic, ranging and power models with the supplied scenario inputs. | 94 runs across six checkers. Task decisions, leader recovery, docking leases and energy balance. |

Build the selected release or debug library using the [build instructions](../../README.md#build-and-run-on-linux). Run the tutorial, navigation and cooperation commands independently or in a single invocation with an output directory. The study INIs and standalone checker commands are linked in the study reports. The [metric definitions](research.md) explain aggregate results and limitations. Missing NED types generally indicate missing features or a mismatched library; verify the feature state and mode before repeating a failed initialization. Configuration errors appear in each simulation log, and membership or checker failures in the campaign or checker logs. A missing study or failed check leaves its suite summary incomplete.

Use Python 3.11 or later. Invocations that include `native`, including `all`, default to debug so that OMNeT++ evaluates `ASSERT`. Other selections default to release. Use `--mode debug` or `--mode release` to choose one mode for the whole invocation. Keep both libraries unchanged throughout the suite. Some Python tests explicitly use the release or debug library regardless of this flag.

## Select checks

| Suite | Coverage and dependencies |
|---|---|
| `tutorial` | All five [tutorial steps](../../tutorials/maritime/doc/index.rst) and seven variations. Checks the acoustic propagation delay, sensitivity cutoff, queue expiry, energy, optical extinction, delivery window, original timestamps and destination expiry. |
| `integration` | [Classroom labs](../../tutorials/maritime/doc/labs.rst), contention, mobile ranging, scheduled mule offload, satellite acquisition and allocated satellite delivery to the BPv7 sink. Includes missed-contact and expiry controls. |
| `extensions` | Live depth-based routing during anchor outage and clock mismatch. Runs the JANUS wake, shared-channel ranging and access, cooperative collection, unified gateway, AIS coexistence and observatory checks with the selected mode. |
| `missions` | Synthetic modem calibration qualification and holdout tests, paired clock calibration, JANUS decoder battery cases, delivery feedback, native online acoustic access and gateway learning, and the eight paired [maritime missions](../../showcases/maritimecapstone/missions/README.md). No field recordings or pre-generated mission captures are needed. |
| `contacts` | Fourteen controlled runs of the observatory. Compare one 12 s ground contact with two 6 s contacts under a common opening delay of 0, 1, 2, 4, 6, 8 or 12 s. Closing times stay fixed. `contacts.json` records the resulting windows, transmissions, unique receipts and first sensor receipt. |
| `python` | Discovers `test*.py` in the maritime example and showcase directories plus this folder. Runs each folder separately so similarly named modules stay isolated. Requires the OMNeT++ Python dependencies, SciPy and [pyais 3.3.1](../../examples/mobility/maritime/README.md). The optional `sgp4` package enables a [reference epoch check](../../showcases/vdes/constellation/test_generate_leo_pass.py). Live NMEA tests have a separate selector. Review each log for optional dependencies and skipped cases. |
| `live` | [Live NMEA loopback](../../examples/aisnmea/test_nmea_live.py) requires a debug build with [NetworkEmulationSupport](../../COMPATIBILITY.md#choose-inet-features), local UDP sockets and permission to trace child processes with `strace`. Set `AIS_NMEA_MULTIPART=1` for the additional long case. |
| `select` | List the extracted unit, module and protocol fixtures without executing them. |
| `native` | Run the selected fixtures with OMNeT++ `opp_test`. Independent files run concurrently under the [worker limit](performance.md#choose-a-worker-limit). |
| `resilience` | [Long simulations](../resilience/README.md) follow AIS renewal, terrestrial VDE service and gateway recovery for 6 to 24 simulated hours. |
| `benchmark` | Paired acoustic medium access comparisons at several sensor counts. Requires SciPy and GNU `/usr/bin/time`. |
| `scale` | AIS vessel fleet and VDE-SAT constellation scaling. Requires GNU `/usr/bin/time`. |

Run the aggregate selection with `python3 tests/maritime/maritime.py all`. It includes both the 3D and live UDP cases, so enable `VisualizationOsg` and `NetworkEmulationSupport` in the same INET tree and build both modes. Request navigation, cooperation and resilience explicitly.

Run the newer mission and feedback experiments independently with `python3 tests/maritime/maritime.py missions --mode release`. The output directory contains one log per component and the saved delivery, online-access and paired-mission results. The battery and online-gateway checkers manage their own temporary results and assert native outcomes before returning.

Run the four navigation studies with `python3 tests/maritime/maritime.py navigation --mode release --jobs 5`. It expands each INI, validates campaign membership and seed metadata, then invokes its existing behavioral checker. The driver saves campaign plans, results, provenance and checker logs under the output directory, with a `studies.json` summary. The selection is opt-in. The original `all` suite retains its existing workload. Python assertions must be enabled.

Run the six cooperative vehicle studies with `python3 tests/maritime/maritime.py cooperation --mode release --jobs 5`. Fleet verification requires both task and formation campaigns, and adaptive docking includes the rounding cases with the checker's `--complete` option. Both suites can be requested together.

Compare saved integrated suite outputs with the offline command:

```sh
python3 tests/maritime/maritime.py compare --kind modes /path/to/release /path/to/debug
```

The comparison requires the matching build and input metadata, verifies complete planned membership and replays the behavioral checkers. It compares recorded scalar/statistic rows and decimal vector timestamps and values, plus relative request/transmission order in the navigation checkers. For a pinned release reference use `--kind parent`. For the targeted standalone adaptive ranging, fleet and adaptive docking campaigns use `--kind standalone`, with a bundle-level `environment.json` containing a `study_paths` mapping from study names to relative campaign directories. The current checker dependencies and the original validation inputs must be available. The comparison does not require an active INET simulation environment.

The visualization checks compare named scalar values, histogram means, and every recorded vector's ordered time and value samples at CSV-R precision 17. The pairs are Step4/Step5, MobileLocalizedVbf/MobileLocalized3d, ConstellationHandover/Constellation3d and ConstellationObservation/ConstellationObservation3d. The network prefix is removed before comparison. These checks cover measured trajectories in Cmdenv. They cannot establish rendering correctness in Qtenv or equality of unrecorded events.

Compare mean delay and battery energy at the precision shown in the tutorial.
In the optical exercise a 1 W emitter illuminates a cone with a 20°
half-angle. The receiver faces the emitter 10 m away on the beam axis. Its
aperture covers 0.01 m².

An extinction coefficient of about 0.3273 m⁻¹ brings received power down to
the 10 µW threshold. The suite tries 0.32 and 0.34 m⁻¹. At the higher setting
the receiver loses both optical observations and still receives the acoustic
one.

## Reproduce native research results

After building the matching libraries, run the policy fixture and nine
[contact scenarios](../../showcases/contactstudy/README.md) in each mode.
The fixture checks the instant a weak report expires and the power at
which the forecast still permits sharing. The contact comparison follows
one reading through the gateway and compares all nine results with
[the recorded controls](../../audit/ocean/contactstudy/controls.json).

```bash
source ./setenv
work=$(mktemp -d)
make check-research MODE=release OUTPUT="$work/contacts-release"
make check-research MODE=debug OUTPUT="$work/contacts-debug"
make check-feedback-reference MODE=release OUTPUT="$work/feedback"
```

The last command runs the [satellite study](../../showcases/vdes/feedback/README.md)
across 12 seeds, three power profiles, four reporting conditions and
four policies. It replays the event trace and compares the summary before
checking both the 576 individual trials and the resulting policy frontier
against the repository. When a comparison fails, find the first differing
trial before interpreting a change in average delay.

CI runs the policy and contact checks once per build mode whenever it
builds the simulator. The Monday schedule and the manual `feedback`
option also run the full satellite comparison in release. They then execute
`make check-placement MODE=release OUTPUT="$work/feedback"` to [compare
receiver placement and power](../../audit/coexistence/placement/README.md)
across another 1,152 passes using that baseline. Look under
`contacts` and `feedback` in the verification artifacts for the generated
results. Use a fresh output directory for each baseline.

Full native CI also runs [Observatory XII](../../showcases/observatoryxii/README.md)
in both modes. Use `make check-observatory-xii MODE=release OUTPUT="$work/xii"`
to compare each observation and the resulting warning, including failures.
The [field comparison](../../audit/ocean/heldout/README.md) has a separate
offline check in `make check-showcases`. Re-extracting observations from
the measurement archives requires the original datasets.

## Run native fixtures

See [verification performance](performance.md) for the focused selection, full CI batch, profiling switches and cache comparisons.

Use the same shell in the ARDORA root. If `$INET_ROOT/src/libINET_dbg.so` is missing, [add the debug build](../../README.md#add-a-debug-build) first. Otherwise, build just ARDORA with `make -j4 MODE=debug`. Use debug for checks that rely on OMNeT++ `ASSERT`. Choose one fixture, a pair, or the complete selection.

```sh
MODE=debug tests/run-test tests/module/BonnMotionInitialSegment_1.test
MODE=debug tests/run-test tests/unit/VdesSlotClock_1.test tests/module/AisSlotObservations_1.test
python3 tests/maritime/maritime.py native --mode debug
```

One file runs directly. With several files, the runner uses the
[automatic worker limit](performance.md#choose-a-worker-limit) and prints
each fixture's output together in completion order. The suite records the
selection in JSON and writes a log per category. Run numbers and order
within a fixture stay unchanged.

After a failure the runner stops assigning new files and lets active
fixtures finish. Use `tests/run-test --jobs 1` before the file list when
you need strict input order or the fixtures share an external resource.
`--keep-going` and the maritime runner's `native --batch` deliberately
continue through failures. Increasing the worker count alone leaves
those options off.

Each fixture gets its own temporary directory and C++ probe library when needed. A predictable directory name lets `ccache` recognize repeated compilations when the toolchain uses it. If that path is occupied, the runner uses a fresh directory. On exit it removes the generated files, objects and probe library together. Existing build products under `out/` stay untouched.

### Check whether a defect is detected

`make check-project` checks that each source fragment occurs exactly once and that its control fixture exists. This catches stale targets after a refactor. The simulation runs below establish whether the fixtures detect the injected faults.

The [verification workflow](../../.github/workflows/verification.yml) runs
mutation checks once per build mode, in the release job and the first debug
job. The [native selection script](../../_scripts/ci-native-selection)
classifies pushes to `main` and pull requests.

| Selection | Faults per mode |
|---|---:|
| Focused run or documentation only (simulation skipped for the latter) | 0 |
| Full native run on a push or pull request, or a manual run with `native` selected | 5 |
| Monday schedule at 03:37 UTC | 43 |

If a check fails, open the `mutations` directory in `verification-release`
or `verification-debug-1`. Compare the fixture's control log with the log
named after the fault. For example, `MarineVdeTerGateway.log` should pass
and `payload.log` should report `Observation bytes differ`. The `.build`
files show whether the library compiled.

After building both modes, run the [mutation checks](mutations.py) in a fresh directory outside `src` and `out`. These checks copy the generated makefile, source and build objects, so leave space for an additional build. Run one mode at a time.

```bash
source ./setenv
work=$(mktemp -d)
python3 tests/maritime/mutations.py --mode release --output "$work/release"
python3 tests/maritime/mutations.py --mode debug --output "$work/debug"
```

The default campaign injects five faults. Add `--extended` to each command
to run 43 faults against 21 fixtures. Two satellite faults keep a veto
active at its expiry time or reject a forecast exactly at the power floor.
The campaign also covers optical
attenuation, AIS sensing and fleet reception, VDE acknowledgment timing,
gateway queue expiry, [capacity recovery](../protocol/maritime/marine-dtn-gateway.md#reusing-queue-and-store-capacity),
[DTN recovery after crashes](../protocol/maritime/marine-dtn-gateway.md#repeated-crashes-with-an-admission-result-in-flight),
[fallback across bearers](../protocol/maritime/marine-unified-gateway.md#two-failed-paths-and-a-later-bundle-contact),
[feedback after outages](../protocol/maritime/marine-unified-gateway.md#learning-from-receipts-after-joint-outages),
sustained fleet overload and
[AIS](../protocol/ais/binary8-application-reception.md) and
[VDE](../protocol/vdes/vde-ter-sessions.md#interrupting-a-transfer-with-another-request-queued)
restart behavior.
Choose a new output directory for each invocation.

Each unmodified control must pass. The runner changes one behavior at a time in a private library, runs the same fixture and requires the expected failure diagnostic. The build logs and fixture output remain in the requested directory. A missing source match, unrelated error or surviving fault stops the campaign. The [review](../../audit/conformance-current/fixture-refresh.md) explains the selected faults and the limits of these results.

## Choose regression coverage

| Change | Local command from the ARDORA root |
|---|---|
| Maritime runner or metric interpretation | `python3 -m unittest discover -s tests/maritime` |
| Python analysis of AIS, VDES, cooperation or ranging | `make check-showcases` |
| Acoustic tutorial | `python3 tests/maritime/maritime.py tutorial --mode release` |
| Ranging, fusion, anchor selection or guidance | `python3 tests/maritime/maritime.py navigation --mode release --jobs 4` |
| Vehicle cooperation, fleet or docking | `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4` |
| Cross-domain or scheduled study verification | `python3 tests/maritime/maritime.py navigation cooperation --mode release --jobs 4` |

For model changes, also select applicable native tests and existing domain checks from the suite table. Keep the libraries unchanged while fixtures run. A cross-mode study comparison requires separately built release and debug libraries and saved outputs from both modes. Keep Python assertions enabled. NumPy is required by the navigation checkers, SciPy by the paired statistical analysis, and SimPy is optional for the separate external-model comparison. A missing required package fails the relevant command. Review the checker log. The optional SimPy case reports an explicit skip.

The [consolidation evidence](../../plan/evidence/maritime-consolidation.md) and [hosted pilot results](../../plan/evidence/maritime-ci-pilot.md) describe the original integrated branch. ARDORA has a separate build and test environment.

## Benchmark the Python scripts

Use `make benchmark-scripts` to measure analysis costs without building the simulator. The command needs Linux, Git, uv and GNU `/usr/bin/time`. It runs Python 3.14 with NumPy 2.5.5 and writes `results/script-benchmarks.json` by default. GitHub Actions saves the same report as the `script-benchmarks` artifact. Timing varies across runners, so the job checks successful execution and repeatable output without imposing speed thresholds.

Run the first command on the reference revision and the second on the candidate, on the same machine under similar load. Keep the report paths outside both checkouts.

```sh
make benchmark-scripts OUTPUT="$HOME/ardora-before.json"
make benchmark-scripts BASELINE="$HOME/ardora-before.json" OUTPUT="$HOME/ardora-after.json"
```

The [driver](benchmark_scripts.py) runs each command once to warm caches, then records three new processes. It measures user plus system CPU time for the command and its children, elapsed time including startup, and peak resident memory (RSS) of the largest process. The JSON retains all samples, their medians, the Git revision, working tree status and environment. A CPU change of −20% means the candidate used one fifth less CPU time. Review memory separately. The driver excludes fixture decompression, input hashing and campaign validation from the timings.

Comparison requires the same workloads, input hashes and byte-identical standard output. A change to the Python or host environment produces a warning. Reuse the same recordings across revisions. Even a new run identifier changes the AIS output. Run `make check-showcases` as well, since summary output covers only part of the behavior.

The two default workloads are synthetic.

* **AIS** analyzes the [101-vessel recording](data/CompareLowLoad-0.csv.xz) with same-channel overlap enabled. It counts 1,841 transmissions from 60 s to just before 239 s, leaving the last second for reception. The [traffic-density configuration](../../showcases/ais/trafficdensity/omnetpp.ini) was `CompareLowLoad`, run and seed 0, with a 240 s time limit. The release build used ARDORA `74e9ffd8`, INET `fc85ff93b4` and OMNeT++ 6.5.0 `66ab32fb91`. The [regression test](test_benchmark_scripts.py) pins the uncompressed CSV digest and checks both receivers.
* **VDES** runs the [fleet study](../../showcases/vdes/constellation/fleet_study.py) with 8 and 16 satellites, four ground stations and a 240 s horizon. The input hash includes the scenario generator and its arguments.

For larger workloads, save results once using the activated release build and the same NumPy version. To regenerate the small AIS recording, substitute `CompareLowLoad` for `CompareHighLoad`.

```sh
work=$(mktemp -d)
mkdir "$work/ais"
(
    cd showcases/ais/trafficdensity || exit 1
    ardora --release -u Cmdenv -c CompareHighLoad -r 0 --result-dir="$work/ais"
)
python3 tests/maritime/maritime.py navigation cooperation --mode release --jobs 4 --output "$work/studies"
```

Replay the same directory with each revision. Each option is independent.

* `--ais` adds a complete recording with arrivals.
* `--studies` validates the saved integrated suites and runs the current checkers on their vectors. With both suites, that covers 171 navigation and 94 cooperation runs.
* `--standards` requires the [local archive and lookup tools](../../doc/project/evidence/standard/archive.md). The input hash covers the source pins and requested clauses. Keep the archive and tools fixed when comparing changes to ARDORA.

```sh
uv run --python 3.14 --with numpy==2.5.5 python tests/maritime/benchmark_scripts.py \
    --ais "$work/ais/CompareHighLoad-0.csv" --studies "$work/studies" \
    --repeat 5 --output "$work/before.json"
```

On the candidate, use `--baseline "$work/before.json" --output "$work/after.json"` in place of the first output option.

## Compare workloads and resource use

```sh
python3 tests/maritime/maritime.py benchmark scale --sizes 4 8 16 --pairs 5
python3 tests/maritime/maritime.py scale --sizes 1 129 255
```

Each size in `scale` runs two separate simulations with the same population
count, first AIS vessels and then satellites. The [orbit generator](../../showcases/vdes/constellation/generate_leo_pass.py)
assigns satellite IDs from 1 through 255 because the identifier occupies one
byte and zero denotes no active satellite. This sets the range for the
combined scale test. The AIS fleet itself can be larger.

The acoustic `benchmark` compares contention between 2 and 128 sensors.
Its [configuration](omnetpp.ini) reserves random stream 0 and assigns
streams 1 through 128 to individual sensors. When you select both suites
or use `all`, the shared size list must fit this narrower range.

The population sizes and seed counts are experiment choices. Each acoustic case uses [SensorFleet](SensorFleet.ned) and [the same traffic settings](omnetpp.ini). A sensor sends ten 48-byte datagrams at 5 s intervals with a random starting phase in [1, 5) s. Each application has a separate random stream. The simulation runs 60 s including a delivery drain. The two configurations alternate order for seeds 0 through `pairs - 1`. Every pair must have exactly the same per-source application departure times and payload sizes.

For each size, `paired.json` reports the two fractions of offered datagrams received by the buoy, by seed. The estimated effect is the mean within-seed difference CSMA minus ALOHA. Its pointwise 95% Student interval treats pairs as independent repetitions. With few seeds, bounded or strongly skewed outcomes can give poor interval coverage. Increase repetitions for research estimates. Timing differences between runs are host observations and have no inferred confidence interval.

The AIS scale test uses the compact moving-vessel grid with shore observation for 100 s. The satellite test generates circular trajectories and selected windows for 240 s with two vessels. It requires an acquisition on the first vessel. Satellites outside the selected pass can still contribute simulation work. These are separate workloads, so compare sizes within a family.

For all three populations the runner records simulation duration, final event number, elapsed wall time and peak resident memory in KiB. Use `execution_s` for simulator timing. It covers process startup, NED loading, simulation and result writing. The broader `wall_s` also covers input staging, copying generated files and cleaning up the working directory. Both exclude pass generation and CSV export. Keep the environment and background load stable for runtime comparisons. The suite does not replace existing fingerprint, statistical or chart baselines.

## Underwater programme

The opt-in `ocean` suite runs once per library mode in verification CI.
It stays separate from `all` so existing jobs can run without SciPy.
Activate a checkout with both library builds and GNU time installed.

```bash
source ./setenv
out=$(mktemp -d)
for mode in release debug; do
    uv run --python 3.14 --with numpy==2.5.5 --with scipy==1.18.1 python \
        tests/maritime/maritime.py ocean --jobs 2 --mode "$mode" --output "$out/$mode" || exit 1
done
diff -u "$out/release/ocean.json" "$out/debug/ocean.json"
```

Open `environment.json` for the revision, local changes, command and
library hashes. The runner verifies both binaries again at the end.
The `ocean/` directory holds logs and per-study results. CI retains
the summaries, environment and study logs. Compare `ocean.json` for
accepted bytes, deadlines, radio energy, access, repair, mapping and
[docked operation](../../showcases/oceantransfer/README.md).
The [four noise seeds](../../showcases/livingocean/PROGRAMME.md)
have explicit mean and spread bounds in each build.

The [fingerprints](ocean-fingerprints.json) are SHA-256 over the
complete gateway and endpoint event CSV files for Full, Suppress,
Lost, Missed and Outage at run 0, seed set 0. Both modes also have
to reproduce the [29-case table](../../showcases/livingocean/results.csv).
Inspect the first changed event and explain the causal change before
replacing any baseline. Machine timing and absolute paths stay out of
the mode comparison. The [measured Doppler study](../../audit/ocean/modems.md)
and [MIoT comparisons](../../audit/ocean/transfer.md) use additional
data or libraries and run separately.

The environment record also includes Python, NumPy and SciPy versions.
The `ocean_inputs` hashes cover scenario, analysis and data files in the
programme directories, including inherited optical, docking and IoT
inputs. The runner rechecks these hashes at completion. Use a fresh
directory outside the source tree. The inventory includes local
untracked inputs and excludes documentation and capture media.
The summary checks case membership before comparing modes. See the
[Phase 1 review](../../audit/ocean/stabilisation.md) for negative controls.

The same suite runs the [live underwater network](../../showcases/oceanaccess/live.md),
[cooperative sensing](../../showcases/cooperativesensing/README.md), the
[synthetic modem fit](../../audit/ocean/physical.md) and twelve
[observatory controls](../../showcases/autonomousobservatory/README.md).
The release/debug comparison includes the fitted curve, radio-state check,
wire submissions, estimates, alarms and energy accounting. The larger
[paired study](../../audit/ocean/observatory.md) and the two measured channel
files are opt-in. The CI controls require no downloads of field recordings.


## Coastal observatory

Run the [third underwater programme](../../showcases/observatoryiii/README.md)
with a fresh directory per build. Select `observatoryiii` for the deterministic
CI subset, or `coastal` to include native radio, receiver, navigation and
gateway controls. Both require the matching INET and ARDORA libraries.
The longer study and its archived comparisons are separate.

```bash
source ./setenv
work=$(mktemp -d)
for mode in release debug; do
    uv run --python 3.14 --with numpy==2.5.5 --with scipy==1.18.1 python \
        tests/maritime/maritime.py coastal --mode "$mode" --jobs 2 --output "$work/$mode" || exit 1
done
cmp "$work"/{release,debug}/observatoryiii/controls.csv
cmp "$work"/{release,debug}/observatoryiii/path/results.json
```

## Observatory IV

Select `observatoryiv` for the eight native contact cases and the three-day
autonomy comparison. The [reproduction guide](../../showcases/observatoryiv/README.md)
also covers the separate 90-day study and its independent scorer.

## Observatory V

Select `observatoryv` for sensing, moving acoustic links, fleet assignment,
the independent contact peer and four three-day policy controls. The
[study guide](../../showcases/observatoryv/README.md) includes the separate
180-day campaign, offline explorer and Fusion Qtenv replay.

## Observatory VI

Select `observatoryvi` for the native packet comparison, moving and
seasonal arrivals, BPv7 codec, power controls and three short policies.
The [reproduction guide](../../showcases/observatoryvi/README.md)
covers the separate 365-day study and its precision rule.

## Observatory VII

Select `observatoryvii` to compare ten synthetic three-day policies and
check sensor states, deadlines, energy conservation, channel records,
calibration screening, missed-event scoring and seven detector responses.
The [guide](../../showcases/observatoryvii/README.md) includes the separate
native gateway and MAC experiments, annual campaign and replay.

## Observatory VIII

Select `observatoryviii` for three matched short runs. They check
local and shore decisions, distress capacity, deadline boundaries,
duplicate handling and energy accounting. The [study guide](../../showcases/observatoryviii/README.md)
covers the separate 40-year pairs, packet tests and regional controls.

## Reproduce the reference comparisons

After building the release library and sourcing `./setenv`, run these
commands from the project root with fresh output directories.

```sh
make MODE=release check-overlap OUTPUT=/tmp/ardora-overlap
make MODE=release check-observatory-xiii OUTPUT=/tmp/ardora-recovery
python3 -S audit/reference/replay.py
```

The native targets compare generated tables with the saved references.
The [offline replay](../../audit/reference/README.md) also scores forecasts
from recorded link counts without access to the original acoustic files.
