# ARDORA verification performance

Two fixtures take 12 s each. Run them together and you can spend 24 s of
worker time while a developer waits just 12 s. Use elapsed time to judge
the wait. To shorten it, find the fixture that kept the last worker busy.

For a controlled simulation workload, start with the
[fleet comparison](../../audit/performance/fleet/README.md).
It separates topology size from the number of active links and queued
records. The scheduled job publishes its medians separately from the
fixture timings because the fleet command runs a prebuilt simulator.

Before comparing timings, check that the runs used the same workload and
comparable compiler caches. Start by identifying which fixtures ran.

* **Full regression** runs every fixture in debug and release. [GitHub Actions](../../.github/workflows/verification.yml) selects it for changes to model code, scenarios, native tests, build inputs or CI scripts on pull requests and pushes to main. It also runs on Mondays at 03:37 UTC and on manual dispatch with `native=true`.
* **Focused checks** run 15 selected fixtures for other changes, such as a project guide. A manual dispatch with `native=false` also runs this selection.
* **Manual sources only** applies when every change in a nonempty push or pull request is to `doc/conf.py`, `doc/index.rst` or a file under `doc/src/`, `doc/_static/` or `doc/_templates/`. The simulation checkout omits these paths. The documentation, Python and source archive checks still run. To obtain simulation results, receiver comparisons and a performance report, dispatch the workflow manually.

Both native selections check the project, manual, model sources, analysis scripts and receiver references. The [selection script](../../_scripts/ci-native-selection) compares the tested tree with the pull request base or the branch tip before a push. It selects full regression if that commit is unavailable in the shallow checkout. Shared radios, helpers and imported networks can affect several suites, so model changes run the complete selection.

## Reproduce the checks

After [building the matching libraries](../../README.md#build-and-run-on-linux), start in the ARDORA root. Use a fresh output directory for each pass.

```bash
source ./setenv
export MODE=debug
make validation JOBS=4
tests/run-test --jobs 2 tests/unit/VdesSlotClock_1.test tests/module/AisSlotObservations_1.test \
    tests/protocol/ais/M13716AisGmskInterference.test tests/module/AcousticLinkBudget_1.test \
    tests/protocol/janus/JanusScheduledService.test tests/protocol/maritime/MarineVdeTerGateway.test
python3 tests/maritime/maritime.py native --mode "$MODE" --jobs 4 --batch --reuse-vdes-probes
```

The receiver checks use separate simulation and export directories and report in reference order. Omitting `JOBS` keeps validation serial. The native batch runs unit, module and protocol selections in order and retains the selection, logs and timings for each category. When a fixture exits with an error, the console names the fixture and its log while the remaining checks continue. Missing, duplicate, skipped or failed results still fail the batch. Without `--batch`, the suite keeps its usual fail-fast behavior.

Full verification uses two debug runners and one release runner. To reproduce one debug batch locally, append `--shard 1` or `--shard 2` to the `maritime.py native` command. Omitting the option runs every fixture. The first byte of the SHA-256 hash of each repository-relative path assigns odd values to batch 1 and even values to batch 2. Adding a fixture leaves every other assignment unchanged. The performance job checks each build against the tracked fixture list. Missing, duplicate, unexpected or failing results in either build fail the workflow.

When a runner restores timings from a previous successful full job, it starts each category with fixtures that have no usable timing, then runs the measured fixtures from longest to shortest. This brings a new fixture's first result forward, although the whole batch can take longer. The runner matches timings by path, so an edited fixture with the same path keeps its previous timing. A cache miss keeps the usual order.

To reproduce the order locally, append `--longest-first /path/to/durations.jsonl` to the native batch command using the artifact for the same mode and shard. Only successful runs with finite, nonnegative durations count. Unmeasured fixtures and fixtures with equal durations retain their relative input order.

For a smaller comparison, pass individual switches after `--jobs`.

```bash
tests/run-test --jobs 4 --batch-generate --reuse-probe-rules --reuse-launcher --limit-ned \
    --keep-going --durations trial.jsonl tests/protocol/vdes/M20922VdesShared*.test
```

* `--batch-generate` runs `opp_test gen` once for distinct, identifier-safe names. Only repeated and ambiguous names use individual generation in a mixed selection. If batch extraction fails, each fixture runs its own extraction for diagnostics.
* `--reuse-probe-rules` copies Makefile rules between single-source probes in the same suite. On its own, this option compiles and links each probe separately.
* `--reuse-vdes-probes` enables batch extraction and shares eligible VDES builds as described below. Each fixture still loads a private copy of the library in a separate simulator process.
* `--reuse-launcher` asks the stock INET launcher for the simulator command once per category. Each fixture starts a new process. A custom `TOOL` or a fixture with a `%env` directive keeps the ordinary launcher.
* `--limit-ned` omits INET examples, showcases, tutorials and test networks. Unit, module, AIS, JANUS, ranging and VDES fixtures can also skip unused scenario, queueing and radio packages. Standalone activities using the generated test network can skip both model trees. Module fixtures with full INET hosts, visualizers or external scenarios keep the broader selection. Omit the option when diagnosing a missing type. Receiver checks use the normal NED path.
* `--durations` records worker elapsed seconds and exit status in a new JSON lines file. Pass `--longest-first trial.jsonl` on a later run to start unmeasured fixtures first. Only the current command selects fixtures and repetitions.
* Replace `--durations` with `--profile` for generation, probe build, startup and simulation loop times with Bash 5. The wrapper adds overhead. A missing finish marker can be intentional in an error test. Batch generation precedes worker timing, so omit both `--batch-generate` and `--reuse-vdes-probes` to measure individual extraction.

## Reuse VDES probes within a batch

A probe is the C++ code that checks the simulated behavior. For example, the satellite transition and visibility fixtures use the same probe but configure different scenarios in their INI files. To run both with a single build, use

```bash
tests/run-test --jobs 2 --reuse-vdes-probes --keep-going --durations vdes.jsonl \
    tests/protocol/vdes/M20922VdeSatSbbTransition.test \
    tests/protocol/vdes/M20922VdeSatVisibilityLoss.test
```

Full CI enables this option separately for each mode and shard. Use it locally on Linux with `flock` and a fixed checkout, build configuration and toolchain for the duration of the batch. Omit it while editing headers or debugging a fixture's generated source.

The runner groups byte-identical `test.cc` files in `tests/protocol/vdes` only when the entire source is one include of a local `*TestSupport.h` header and the other generated files are INI or NED inputs. Additional C++ declarations, local header overrides and ambiguous fixture names keep their private builds. Each group uses a fresh directory that the runner removes after the batch. Before copying a library, the worker checks the previous build succeeded and asks Make to check its compiler dependencies. A missing dependency file forces a rebuild.

Workers wait for the group's first build, then release the lock before running their simulations. A `Reused VDES probe` message identifies a copy. Compiler records count actual builds, while each fixture's elapsed time includes any wait for its probe. Compare complete batches with the same worker count and compiler cache state to measure the effect on turnaround.

## Reuse compiled objects across local worktrees

When two checkouts use the same ccache-enabled compiler and shared framework
installations, run these commands from **each** ARDORA root, starting with
the checkout that populates the cache.

```bash
source ./setenv
_scripts/with-worktree-cache make -j4 MODE=release
MODE=release _scripts/with-worktree-cache tests/run-test tests/unit/VdesSlotClock_1.test
```

By default, debug information can tie an object to its build directory,
even in release mode. Probe builds also pass an absolute ARDORA include
path. The wrapper sets `CCACHE_BASEDIR` to this checkout and appends a
debug path mapping to `CFLAGS_EXTRA` for one command. Each generated
Makefile maps its compilation directory to `.`. A debugger may need the
checkout's `src` directory on its source path. Use ordinary builds when
you need absolute debug paths. Switching between the two changes compiler
flags and can trigger a rebuild.

The first compilation still costs time. Cache hits reuse objects while
each checkout links its own libraries and runs its own simulations. Use
`CCACHE_STATSLOG` with a separate log per command and inspect it with
`ccache --show-log-stats` to distinguish hits from recompilation.

## Interpret the workflow summary

The **performance** artifact retains the current measurements and up to twelve previous distinct main commits. Focused and complete runs have separate histories. A dash means no comparable sample. Compare script medians only for matching environments and input hashes. Different output for the same benchmark inputs fails the report. Timing changes alone are advisory.

Build, receiver validation and native timings compare independently on the same runner CPU model, framework key and framework cache status. Input fingerprints include the command and relevant tracked files. A fixture edit invalidates the native comparison while preserving receiver comparisons. Build time covers ARDORA. Peak memory is the largest child process RSS. Summed worker seconds include overlap, so use phase wall time for turnaround.

Inspect `verification-release` and either `verification-debug` (focused) or both `verification-debug-1` and `verification-debug-2` (full) for fixture logs, `durations.jsonl` and compiler records. The first debug runner validates receivers and supplies setup, build and validation times. Full debug wall time for native fixtures is the longer batch duration. Native CPU time and compiler counts sum both debug runners. The report compares timings only when CPU models and framework cache states match across runs.

In full verification, the second debug runner runs the underwater experiments while the first checks maritime services and satellite scenarios. In focused verification, the single debug runner handles both workloads. The performance job compares the same files from `ocean-debug` and `ocean-release` in either case.

The family tables show median and nearest-rank 90th percentile fixture times. A warm native sample has at least 95% compiler hits. After six matching warm commits, the report compares median native wall time for the last three commits with the preceding three. A rise of 10% prompts review. It also flags two consecutive matching samples at least 20% above the preceding median when three or more older samples exist.

The setup table measures the interval from starting the two framework checkouts and Ubuntu installation to completing the concurrent restores and installation. A partial package hit means the runner fetched missing archives. A fallback means it also had to refresh package lists. A compiler fallback means the runner restored a snapshot under a related key. The slowdown check compares setup times only when both cache states match.

For workflows that ran simulations, measure queueing and setup with `_scripts/ci-turnaround RUN_ID [RUN_ID ...]` with the GitHub CLI. Compare successful first attempts of the same selection and cache state. Setup and restore times can overlap. Use `total` for elapsed time including the performance report and `runner_seconds` for the sum of all job durations.

## Build and cache choices

Ubuntu package lists and downloads include OpenSSL and expire weekly by key. Simulation jobs skip tools used only for documentation, debugging and host networking. Installation overlaps the two pinned source fetches and compiler cache restoration. A cached package list also carries a fingerprint of the installed build environment. The runner uses that fingerprint to start restoring OMNeT++ and INET early. It checks the keys against the installed versions before using either library. A mismatch discards the restored trees and recovers the pinned sources from Git. A stalled fetch gets 15 seconds, then one fresh attempt with a 60-second timeout. The library keys include the installation path, installed dependencies, toolchain, runner image, architecture, mode, revisions and build flags.

The checkout gives INET's `.msg` files fresh timestamps, while cached `*_m.h` headers retain their original build times. When Make sees a newer message source, it can regenerate the header or reject a reusable probe that includes it. Once the cache key confirms the pinned INET revision and build environment, CI refreshes the restored headers' modification times before building ARDORA. Later changes to sources or headers still invalidate dependent probes.

An older compiler snapshot can miss on the first run after this change. INET generates its headers with `-PINET_API`, but the ARDORA Makefile used `-PARDORA_API` when it regenerated them during service checks. For example, a probe compiled with `-DINET_IMPORT` sees a default visibility attribute on `ConfigureRadioCommand` in INET's header. The regenerated declaration lacked that attribute, so ccache correctly rejected the earlier object. Once a successful job saves objects built with INET's own headers, a later job can reuse them even after the timestamp refresh.

Full verification uses `-Og -D_GLIBCXX_ASSERTIONS=1` for debug OMNeT++ and binds calls to functions defined inside INET at link time with `-Wl,-Bsymbolic-functions` in both modes. This preserves debug checks but can affect stepping and function interposition. Focused and local builds keep their original flags. A cold debug INET build without a compiler archive precompiles its header before starting parallel compilation.

Successful pushes and full runs on main save separate ARDORA compiler snapshots for each selection. When a job restores a compact snapshot, ccache also checks a small incremental archive tied to that snapshot and selection. Even an exact GitHub archive match can lack an object that ccache needs. For example, a change to one probe adds its new object to the incremental archive. The next run can recover that object while using the original snapshot for the rest. The secondary store is a directory on the runner. Its hits appear as `remote_storage_hit` in `ccache.txt` and count toward the compiler hit total. Inspect `build-compiler.log` and `native-compiler.log` for individual results.

A run with no compiler misses skips the upload. When the snapshot key changes, the job saves a fresh compact snapshot if at least five active objects came from outside the restored snapshot. Before saving, it drops entries unused for an hour. Otherwise, the job saves only the incremental archive.

The incremental archive is limited to 16 MiB, roughly the size of a focused release snapshot. If it grows larger, the job saves a compact snapshot when the key is new. GitHub keeps existing keys immutable, so the job skips an oversized upload on an exact match.

Run `_scripts/ci-prune-probes` to preview older snapshots eligible for deletion. Only `--apply` deletes them. It retains the newest two and the most recently accessed snapshot in each group.

## Why release runs on one runner

Two release runners saved 2 s in median workflow time and consumed 70 more runner seconds (19%) in a four-run comparison. Debug finished last in both split runs. The small elapsed difference falls within the observed variation, so the workflow keeps one release runner.

All four GitHub Actions runs at [`818c9bdb`](https://github.com/mgonzalezlopezudc/ardora/commit/818c9bdb98a0f230c37c2c9f520fbca3edc3787b) used two debug runners. Both builds passed all 407 fixtures and six receiver checks. Every framework restore and compiler request hit the cache. Runner CPUs varied, and some runners needed additional Ubuntu packages. These runs measure the cost of the two configurations on hosted runners. They cannot isolate the effect of the split from differences in hardware and setup.

| Verification run | Release runners | Through last check (s) | Including report (s) | Runner seconds |
|---|---:|---:|---:|---:|
| [51862545914](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862545914) | 1 | 122 | 130 | 359 |
| [51862552513](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862552513) | 2 | 122 | 134 | 458 |
| [51862664826](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862664826) | 2 | 120 | 129 | 419 |
| [51862671037](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862671037) | 1 | 121 | 137 | 378 |

## Local simulator startup

A short fixture can spend more CPU time loading network definitions than running events. To isolate that cost, the following measurements launch an empty `network PerfTest {}` with Cmdenv, OMNeT++ 6.5.0 and INET 4.8.0. Each cell gives median user plus system CPU seconds for six fresh processes on one shared Linux host. The order alternated between passes. Each process loaded both libraries and reached `finish()`. The count includes the test network itself.

| Launch and network selection | NED files | Release CPU s | Debug CPU s |
|---|---:|---:|---:|
| Original module selection | 1,554 | 0.603 | 1.338 |
| Original radio selection | 663 | 0.418 | 0.844 |
| Reuse launcher arguments with the original radio selection | 663 | 0.381 | 0.832 |
| Reuse arguments and trim unused queueing and wireless packages | 533 | 0.362 | 0.760 |
| Reuse arguments for a standalone activity | 1 | 0.275 | 0.518 |

The narrower radio selection applies to 273 of the 407 fixtures. Another 45 standalone activities can skip both model trees. All other fixtures keep the broader network selection. The measurements exclude probe compilation and the one-time cost of resolving launcher arguments. The empty network does not exercise any protocol behavior.

## Local VDES measurements

The following pairs isolate two changes on one Linux host with OMNeT++ 6.5.0 and INET 4.8.0. Each number is user plus system CPU time for one release pass of `opp_test run` with the same compiled probe, reduced NED path and selected runs within each pair. The host was shared. These numbers characterize these fixtures and cannot predict GitHub Actions wall time.

| Change | Fixture | Runs | Before (CPU s) | After (CPU s) |
|---|---|---:|---:|---:|
| Retain probe observations and warnings | M20922VdesSharedMode28 | 63 | 25.15 | 12.79 |
| Same logging change | M20922VdesSharedInterference | 66 | 15.18 | 6.32 |
| Same logging change | M20922VdesUncoordinatedSharing | 128 | 29.57 | 14.54 |
| Cache containing nodes with reduced logging on both sides | M20922VdesSharedMode28 | 63 | 12.58 | 9.53 |

For the first three pairs, only the two `cmdenv-log-level` settings changed. Combined standard output fell from 483,837,721 to 404,501 bytes. The last pair used separate builds with and without the node cache. Every fixture check passed. The selected probe lines and the scalar, statistic, field and histogram bin records matched within every pair.

The radio medium remembers which node each radio belongs to. When a module
changes parent or disappears, the medium must discard that entry.
[VdesRadioNodes_1](../module/VdesRadioNodes_1.test) moves a port between
stations and deletes it.

A separate [detector test](../unit/VdeSatBulletinDetector_1.test) checks code
selection, delay, ties and local peaks. The two candidate sequences, SS0 and
SS1, share the calculations for carrier correction and energy.

## Follow-up measurements

These local comparisons used the same host and timing method. The VDES row reports the median of three passes per build. Each other row reports one paired pass. The model comparisons use the same reduced log settings on both sides.

| Change | Fixture | Build | Before (CPU s) | After (CPU s) |
|---|---|---|---:|---:|
| Keep observer messages and warnings, suppress event banners in GroupAssignmentSelectors | Ten AIS fixtures combined | Release | 54.30 | 28.14 |
| Keep probe messages and warnings | JanusAcousticNoiseObservation_1 | Debug | 37.81 | 10.81 |
| Partition the listening window before the noise spectrum | JanusAcousticNoiseObservation_1 | Debug | 10.81 | 2.25 |
| Cache the satellite marker on the radio or its ancestors | M20922VdesSharedMode28 | Release | 8.36 | 7.96 |

The AIS log comparison covers CsSafetyAck, InterrogationBusyRetry, ClassBCsSensing, GroupAssignmentSelectors, Interrogation, ClassBCsReports, IntentionalMobileSlotReuse, ClassBCsRelativeAssignment, RepeatedQuietCommand and ClassBCsThreshold. Combined standard output fell from 436,268,430 to 130,413 bytes. The event counts, observer messages, scalar records and additional sensing and choice files matched.

The [idle AIS test](../module/AisBackgroundNoise_1.test) compares power at the pulse boundaries with INET. In a separate timing probe, 100,000 calls to compute noise and find its maximum for the first pulse took 1.126 CPU s with INET and 0.345 CPU s with the AIS shortcut in debug. Release took 0.090 and 0.022 CPU s respectively. These are medians of three batches per implementation with equal accumulated power. The whole CsSafetyAck fixture with reduced logging took 20.45 and 20.44 CPU s in the final debug comparison. The isolated gain had little effect on that run.

The JANUS receiver listens from 9440 to 13600 Hz. Only 416 of the analytical model's 4900 bins contribute to this band. The model still handles partial bins, time-varying levels and receiver position. For satellite links the path loss model checks geometry and propagation speed on every reception. It clears the marker cache on reparenting or deletion, including changes to ancestors.

## Class A daily reports

[M13716AisClassAStaticReport](../protocol/ais/M13716AisClassAStaticReport.test) runs five scenarios for just over 24 simulated hours each. Only the last two need a scripted transmitter to reserve slots on both AIS channels. The original sender also had two receivers. Their sinks discarded every packet and recorded millions of data-rate samples. Using a radio in transmitter mode only for the two reservation cases cut the combined vector files from 551 MB to 38 MB. The ship and shore radios still record their statistics.

| Local CPU time for all five runs | Original sender | Transmitter only |
|---|---:|---:|
| Debug | 149.91 s | 105.02 s |
| Release | 24.57 s | 14.05 s |

Each pair used one pass of `opp_test run` with prebuilt probes and the same libraries, seed and simulation limits. A separate release probe compared 238,699 ship and shore observations in order. The station, direction, times, channel, bandwidth, message identity and re-encoded frame bits matched. Removing the sinks changes event numbers, so the radio-state comparison used simulation times and values.

## Scripted AIS traffic and satellite sharing

In 22 more AIS fixtures, the [scripted radio](../protocol/ais/fixture/ScriptedAisRadio.ned) transmits through the production AIS transmitter. It retains the carrier-sense ramp where configured. Removing the two listening radios and their sinks changes event numbers and medium workload counters. The stations being tested retain their receivers. In both builds, the 163 scenarios preserved transmission counts and all 496,191 retained vector samples by time and value.

### Uncoordinated satellite sharing

The [sharing fixture](../protocol/vdes/M20922VdesUncoordinatedSharing.test) runs 432 trials in one simulator process. Each of six link profiles uses eight access seeds, and each seed repeats the same terrestrial transmissions under nine satellite policies. The [checker](../protocol/vdes/check-uncoordinated-sharing.py) compares the probe's V55 observations across those policies. It first verifies that the transmission schedule stayed fixed so that changes in delivery can be attributed to the satellite policy.

The simulator loads the network definitions once, but builds and initializes a fresh network for every trial. This distinction matters when interpreting `--profile`. Its `startup_s` ends at the first event loop, and `simulation_s` adds up the time inside all 432 loops. The gap between their sum and the fixture's elapsed time includes setting up the next 431 networks and finishing each trial.

| Share of simulator CPU time in two local replays per build | Debug | Release |
|---|---:|---:|
| Processing events | 53–54% | 39–40% |
| Building networks | 30–31% | 40–41% |
| Preparing, initializing and finishing runs, including process startup and exit | 16–17% | 20% |

These replays used the same prebuilt probe within each mode. They measured simulator CPU time at the Cmdenv progress messages on Linux with OMNeT++ 6.5.0 and INET 4.8.0. All 23,364 V55 lines and all 432 final event counts matched across builds. In separate passes through the native runner, the checker took less than 0.1 s in each build.

An earlier version had 128 trials. On that matrix, disabling parameter and statistic recording reduced local debug CPU time from 48.07 s to 37.62 s and release from 15.13 s to 12.67 s. Each pair used one pass with the same compiled probe on a shared host. All 6,792 V55 lines and each trial's final event count matched. Remove the two recording overrides to inspect the full result files.
