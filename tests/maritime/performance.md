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
* **Documentation only** runs the documentation, Python and source archive checks when a nonempty push or pull request changes only the manual or the four maritime test guides, including edits to both. To obtain fresh simulation results, receiver comparisons and a performance report, dispatch the workflow manually.

The manual covers `doc/conf.py`, `doc/index.rst` and files under `doc/src/`, `doc/_static/` and `doc/_templates/`. The guides are `README.md`, `ais-cadence.md`, `performance.md` and `research.md` directly under `tests/maritime/`. The six named paths must be regular, nonexecutable files whenever present in either revision. Other Markdown files can supply simulation inputs.

Both native selections check the project, manual, model sources, analysis scripts and receiver references. The [selection script](../../_scripts/ci-native-selection) compares the tested tree with the pull request base or the branch tip before a push. It selects full regression if that commit is unavailable in the shallow checkout. Shared radios, helpers and imported networks can affect several suites, so model changes run the complete selection.

## Choose a worker limit

Leave `ARDORA_JOBS` unset for everyday use. ARDORA chooses a limit for
each command and schedules independent work up to that limit. For example,
the VDES `Busy` scenario combines two fleet sizes with two isolation
settings. On a machine with four available cores, the campaign can run all
four combinations together. A single run of `VdeTerControlled` still uses
one simulator, even on the same machine.

| Task | What can run together | How to select the work |
|---|---|---|
| Check a change | Independent `.test` files | Pass the affected paths to `tests/run-test`. |
| Run the native regression | Files within one category at a time | `python3 tests/maritime/maritime.py native` visits unit, module and protocol in order. |
| Check a receiver model | Six configurations with separate outputs | `make validation` reports results in reference order. |
| Explore an example or tutorial | One simulator per selected run | Launch `ardora` in the scenario directory. A direct run or a Qtenv session starts no worker pool. |
| Run a research campaign | INI queries, then independent run numbers | Use `tests/maritime/campaign.py` with a catalogue pattern. Add `--list` to inspect the plan before simulating. |
| Verify a showcase | Independent cases in checkers that accept `--jobs` | Select a maritime suite such as `ocean`, `coastal` or `navigation`, or invoke its checker directly. Preparation and dependent checks keep their order. |

Use the first applicable setting below. The same policy applies to
the standards campaign's native replay and the AIS GMSK reference generator.
The [GMSK calibration command](../protocol/ais/phy-gmsk-reception.md)
defaults to one OpenBLAS thread per worker because separate processes
already share the trials. It preserves an explicit `OPENBLAS_NUM_THREADS`.

1. Pass `--jobs N` to the runner, `-jN` to `tests/run-test`, or `JOBS=N`
   to `make validation`. Use `auto` to request automatic detection even
   when the environment specifies a number.
2. Set `ARDORA_JOBS` to a positive integer or `auto` for commands in the
   current shell. An explicit number overrides automatic resource estimates.
3. With no setting, the [shared helper](../ardora_jobs.py) uses `auto`.
   On Linux it counts distinct physical cores within the process's CPU
   affinity, so two hardware threads on the same core count once. It
   rounds CPU quotas down to whole workers and takes the tightest visible
   cgroup v2 limit, including parent groups. It allows one worker per GiB
   of available host memory or remaining cgroup memory, whichever is
   smaller. This is a scheduling estimate. Large probes or simulations
   may need more memory, so lower the limit if needed. Missing resource
   limits are ignored. Unknown CPU topology falls back to one worker,
   which is also the minimum under a fractional quota or memory pressure.

Set `ARDORA_JOBS_VERBOSE=1` to print the decision on standard error. Each
number is a worker limit. For example, `physical cores=4, host memory=17`
permits four workers unless a cgroup imposes a tighter constraint. An
explicit worker count bypasses detection.

Linux charges cached files to the cgroup that read them, so subtracting
`memory.current` directly from `memory.max` can make a build look short
of memory even after its compilers exit. At each finite limit the helper
credits the smaller of `inactive_file` and `file - shmem`, then discounts
mapped, dirty and writeback pages. The credit cannot be negative or
exceed current usage. Missing cache counters disable the credit for that
group. These [kernel counters](https://docs.kernel.org/admin-guide/cgroup-v2.html#memory-interface-files)
estimate what Linux might reclaim. They cannot guarantee that memory
will become available in time.

From the configured repository root, these commands illustrate the scope
of each setting. Use a fresh directory for every campaign.

```bash
export ARDORA_JOBS=2
MODE=debug tests/run-test tests/protocol/vdes/M20922VdeTer*.test
python3 tests/maritime/maritime.py native --mode debug --jobs 1
make validation MODE=release JOBS=auto
unset ARDORA_JOBS

work=$(mktemp -d)
python3 tests/maritime/campaign.py "$work/busy" --mode release \
    --pattern '^showcases/vdes/aiscoexistence/omnetpp\.ini:Busy$'
```

The maritime runner passes its resolved limit to the checkers it launches.
The maritime and campaign runners record that limit as `jobs` in
`environment.json`, and receiver validation records it in `report.json`.
Actual concurrency depends on how many independent cases are ready.

The campaign runner starts one Cmdenv process per configuration for the
Quiet, Transition and Noisy sweeps in `showcases/acousticmodems/omnetpp.ini`.
Each repetition has its own seed, result directory and log. The `batch` field
in a result points to the shared process log and `execution.json`, which
records timing once for the group. A failed process invalidates the group.
A successful process must still produce completion evidence for each seed.
Use `--isolate-runs` to diagnose a failure in a fresh process per seed.
An explicit `--timeout` also isolates runs so the limit applies to each one.
The default timeout is 300 seconds per process. Other scenarios keep their
private working directories because they may export files with fixed names.

Each invocation has its own budget. Two agents running separate commands
can each use all available cores. On a four-core machine, give each
`ARDORA_JOBS=2` if both will be busy. Use one worker for shared ports,
debugging in input order and isolated timing comparisons. For a throughput
comparison, fix the worker count, build mode, inputs and cache conditions.
Process priority stays unchanged. On Linux you can start a background
command with `nice -n 5` to lower its CPU priority. Setting `TOOL` globally
disables launcher reuse in native batches.

Use `make -jN` for direct builds. Mutation checks and the JANUS, OLSR
and TCPCL probes compile code in private directories. For these builds,
`ARDORA_BUILD_JOBS` accepts a positive integer or `auto`. When unset,
the scripts respect a parallelism setting inherited through `MAKEFLAGS`
and otherwise use the same automatic resource estimate as the runners.
For example, `ARDORA_BUILD_JOBS=2` allows two compilation jobs while
mutations still run one at a time. `ARDORA_JOBS` controls the runners
independently. Build debug and release separately in a checkout because
both regenerate the same Makefile.

CI pins four workers for native fixtures, receiver validation and
underwater checks. The long resilience suite has three independent fixtures
and uses three workers.

### Measured memory use

On a four-core Linux host, the largest observed peak came from compiling
four VDE-SAT fixtures together. The table shows one run per setting.
Proportional set size (PSS) divides shared pages among the processes
using them. The sampler summed PSS across each command and its descendants
at median intervals of 33–60 ms, so short peaks may be missing.

| Workload | Peak MiB, 1 worker | Peak MiB, 4 workers | Seconds, 1 worker | Seconds, 4 workers |
|---|---:|---:|---:|---:|
| Four debug unit fixtures, empty compiler cache | 199 | 485 | 15.99 | 4.29 |
| Same units, four direct cache hits | 178 | 350 | 5.51 | 1.69 |
| Four debug VDE-SAT fixtures, compiler cache disabled | 353 | 1,127 | 42.54 | 13.73 |
| Six release receiver configurations | 136 | 266 | 5.26 | 2.58 |
| Ten release acoustic sensitivity cases | 141 | 272 | 8.36 | 3.48 |
| Seven release ocean physics replays | 138 | 270 | 9.09 | 4.88 |

These samples leave room within the 1 GiB allowance per worker. They
cover a subset of the project and omit some kernel charges. Background
load varied, including library hashing during the serial VDE-SAT run.

A separate check ran release receiver validation in three cgroup v2
services after reading temporary files. Each service used the old worker
count twice and the new count twice, in that order and then in reverse.
The table reports mean elapsed seconds. All 12 runs produced the same
six receiver outcomes and none reached its memory limit. In the 2.25 GiB
group, allocating another 512 MiB of private memory reduced the new
limit from two workers to one while the file cache remained present.

| Memory cap | Inactive file cache at start | Workers before → after | Seconds before → after |
|---|---:|---:|---:|
| 2.25 GiB | 832 MiB | 1 → 2 | 5.36 → 3.09 |
| 4.25 GiB | 1,197 MiB | 3 → 4 | 2.28 → 2.12 |
| 5 GiB | 1,076 MiB | 3 → 4 | 2.32 → 2.19 |

## Reproduce the checks

After [building the matching libraries](../../README.md#build-and-run-on-linux), start in the ARDORA root. Use a fresh output directory for each pass.

```bash
source ./setenv
export MODE=debug
make validation JOBS=4
tests/run-test --jobs 4 tests/unit/VdesSlotClock_1.test tests/module/AisSlotObservations_1.test \
    tests/protocol/ais/M13716AisGmskInterference.test tests/module/AcousticLinkBudget_1.test \
    tests/protocol/janus/JanusScheduledService.test tests/protocol/maritime/MarineVdeTerGateway.test
python3 tests/maritime/maritime.py native --mode "$MODE" --jobs 4 --batch --reuse-vdes-probes
```

The receiver checks use separate simulation and export directories and report in reference order. Use `JOBS=1` for serial validation. The native batch runs unit, module and protocol selections in order and retains the selection, logs and timings for each category. When a fixture exits with an error, the console names the fixture and its log while the remaining checks continue. Missing, duplicate, skipped or failed results still fail the batch. Without `--batch`, the suite keeps its usual fail-fast behavior.

Full verification distributes native fixtures across two debug runners and one release runner. To reproduce one debug batch locally, append `--shard 1` or `--shard 2` to the `maritime.py native` command. Omitting the option runs every fixture. The first byte of the SHA-256 hash of each repository-relative path assigns odd values to batch 1 and even values to batch 2. Adding a fixture leaves every other assignment unchanged. The performance job checks each build against the tracked fixture list. Missing, duplicate, unexpected or failing results in either build fail the workflow.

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

Full verification assigns the underwater experiments to two additional runners, one per build mode. They restore the corresponding compiler caches and leave cache updates to the native jobs. Focused verification keeps underwater experiments on the existing debug and release runners. The performance job compares the same files from `ocean-debug` and `ocean-release` in either case.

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

Two release runners saved 2 s in median workflow time and consumed 70 more runner seconds (19%) in a four-run comparison. Debug finished last in both split runs. The small elapsed difference falls within the observed variation, so one runner still handles all release fixtures.

All four GitHub Actions runs at [`818c9bdb`](https://github.com/mgonzalezlopezudc/ardora/commit/818c9bdb98a0f230c37c2c9f520fbca3edc3787b) used two debug runners. Both builds passed all 407 fixtures and six receiver checks. Every framework restore and compiler request hit the cache. Runner CPUs varied, and some runners needed additional Ubuntu packages. These runs measure the cost of the two configurations on hosted runners. They cannot isolate the effect of the split from differences in hardware and setup.

| Verification run | Release runners | Through last check (s) | Including report (s) | Runner seconds |
|---|---:|---:|---:|---:|
| [51862545914](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862545914) | 1 | 122 | 130 | 359 |
| [51862552513](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862552513) | 2 | 122 | 134 | 458 |
| [51862664826](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862664826) | 2 | 120 | 129 | 419 |
| [51862671037](https://github.com/mgonzalezlopezudc/ardora/actions/runs/51862671037) | 1 | 121 | 137 | 378 |

## Running the underwater campaigns independently

The number of simultaneous jobs and the number of workers per job solve
different problems. [GitHub Pro](https://docs.github.com/en/actions/reference/limits#job-concurrency-limits-for-github-hosted-runners)
allows up to 40 concurrent standard jobs across the account. Each
[public Ubuntu 24.04 runner](https://docs.github.com/en/actions/reference/runners/github-hosted-runners#standard-github-hosted-runners-for-public-repositories)
provides four CPUs and 16 GB of RAM. Standard runner compute is free for
public repositories. Each additional job still repeats setup and can
wait in a queue.

In five full pushes from [c5ce977a](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52661001066)
through [8ecf1c69](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52795269536),
release finished last three times and the second debug batch twice.
Release native fixtures consumed 3.84–3.88 CPU seconds per elapsed second.
Moving the underwater campaigns to their own runners lets them overlap
with the native checks in both modes.

Two manual dispatches used the same code at `8ecf1c69` with different
workflow files. Both restored scheduling hints without publishing updates.
Elapsed time spans workflow creation to completion. Runner time sums job
durations, so overlapping jobs contribute separately.

| Full verification | Peak concurrent jobs | Elapsed | Runner seconds | Last check |
|---|---:|---:|---:|---|
| [Underwater checks inline](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52805000838) | 6 | 7 min 12 s | 1,284 | Release |
| [Dedicated underwater jobs](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52805015100) | 8 | 6 min 41 s | 1,483 | Debug underwater |

The split saved 31 s in this pair at a cost of 199 additional runner
seconds. Both runs passed 544 native fixtures in each mode. All 19
underwater comparison files matched byte for byte across both schedules
and modes. Framework and native compiler caches were warm. The runners
had different CPU models and the same debug underwater step took 208 s
and 325 s respectively. One pair cannot establish a typical saving,
particularly when a cold cache requires additional framework builds.

### Worker counts inside each job

The [worker trial](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52804900620)
ran both counts on each of four standard runners. In each build mode
one runner started with two workers and the other with four. Each
warmed the 15 focused fixture builds first. The table gives mean
seconds per command across the two runners in each mode. The comparison
used the full workflow's build flags and the committed checkers at
`8ecf1c69`.

| Workload | Release, 2 | Release, 4 | Debug, 2 | Debug, 4 |
|---|---:|---:|---:|---:|
| 15 focused fixtures | 5.58 | 4.06 | 4.91 | 3.68 |
| Six receiver configurations | 2.27 | 1.91 | 7.53 | 5.86 |
| Underwater campaigns | 146.83 | 142.79 | 207.28 | 205.06 |

Four workers shortened the focused checks on every runner. Validation
was faster in three of four comparisons. Underwater wall time fell on
all four runners, though the mean gain was only 1–3% and total CPU
time rose by 8–11%. CI favors elapsed time because the runner is already
allocated to that job. The full scheduling comparison above held
underwater concurrency at two in both runs, so its 31 s saving excludes
this separate change. The two effects need not add together.

## Where the underwater campaign spends time

The underwater step took 288–331 s in debug and 134–146 s in release across
two full runs ([52661001066](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52661001066)
and [52664274745](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52664274745))
and one [focused run](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52666308007).
All six invocations used two workers and recorded the same 293 ocean input
hashes. Each pair of artifacts agreed on all 19 files compared by CI.

Four of the 37 commands accounted for 50–58% of each debug step.
The [campaign driver](maritime.py) prints each command before launching it.
Measure from that line to the next command or completion message. These
intervals include any checks between commands and can vary with log delivery.

| Experiment | Median debug (s) | Median release (s) |
|---|---:|---:|
| [Acoustic replay](../../showcases/oceanphysics/check.py) | 90.6 | 6.6 |
| [Native observatory](../../showcases/nativeobservatory/check.py) | 57.6 | 7.3 |
| [Living Ocean comparisons](../../showcases/livingocean/check.py) | 22.6 | 15.5 |
| [Living Ocean device trials](../../showcases/livingocean/programme.py) | 17.8 | 6.9 |

The two longest checks need different approaches. In a local debug run of
`dcced91d`, each of the seven acoustic replays took 13–18 s for 100 receptions.
In the native observatory, the 512-site `Fleet` case alone took 105 of 123 s.
The local runs reproduced the hosted reception results and site inventory
in both modes.

In a separate local trial, two workers shared the seven replays while
each case kept its own output directory. The serial and parallel checks
started together on a host with eight logical CPUs. Debug elapsed time
fell from 102.5 to 63.9 s, although child CPU time rose from 101.2 to
111.7 s. Release elapsed time fell from 8.7 to 6.3 s. Both schedules
produced identical `results.json` files and vector data within each mode.
This single trial measured the replay command locally. The underwater
campaign now passes its `--jobs` limit to the [replay checker](../../showcases/oceanphysics/README.md).
CI requests four workers. Local runs use the [worker policy](#choose-a-worker-limit).

Check which job finished last before estimating the payoff. In the second
full run, release finished 22 s before the second debug runner. Even a
minute saved on that debug runner alone would have moved the start of the
performance report forward by at most 22 s.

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
