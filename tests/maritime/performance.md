# ARDORA verification performance

Two fixtures take 12 s each. When they run together they can finish in 12 s, although their worker times add up to 24 s. Use elapsed time to judge how long a developer waits. Use individual timings to find the fixture that kept the last worker busy.

This guide shows how to reproduce a verification run, read the timing report and check whether two builds used comparable compiler caches. Choose the same workload on both sides of a comparison.

* **Focused checks** run the receiver references and six selected fixtures. [GitHub Actions](../../.github/workflows/verification.yml) uses this selection for pushes to main and pull requests.
* **Full regression** runs every fixture, including the focused six, once in debug and once in release. The Monday 03:37 UTC schedule and a manual dispatch with `native=true` select this workload.

Both selections also check the project, manual, model sources, analysis scripts and receiver references.

## Reproduce the checks

After [building the matching libraries](../../README.md#build-and-run-on-linux), start in the ARDORA root. Use a fresh output directory for each pass.

```bash
source ./setenv
export MODE=debug
make validation JOBS=4
tests/run-test --jobs 2 tests/unit/VdesSlotClock_1.test tests/module/AisSlotObservations_1.test \
    tests/protocol/ais/M13716AisGmskInterference.test tests/module/AcousticLinkBudget_1.test \
    tests/protocol/janus/JanusScheduledService.test tests/protocol/maritime/MarineVdeTerGateway.test
python3 tests/maritime/maritime.py native --mode "$MODE" --jobs 4 --batch
```

The receiver checks use separate simulation and export directories and report in reference order. Omitting `JOBS` keeps validation serial. The native batch runs unit, module and protocol selections in order. It retains the selection, logs and timings for each category, continues after fixture failures and rejects missing, duplicate, skipped or failed results. Without `--batch`, the suite keeps its usual fail-fast behavior.

Full verification splits debug fixtures across two runners. Append `--shard 1` or `--shard 2` to reproduce one batch. Omitting the option runs every fixture. The first byte of the SHA-256 hash of each repository-relative path assigns odd values to batch 1 and even values to batch 2. Adding a fixture leaves every other assignment unchanged. The performance job checks the combined debug results and the release results against the tracked fixture list.

Each runner starts the longest fixtures first within each category, using durations from its last successful full job. A cache miss keeps the usual order. New fixtures still run, and removed fixtures stay out of the selection. To reproduce this ordering locally, append `--longest-first /path/to/durations.jsonl` to the native batch command using the matching verification artifact.

For a smaller comparison, pass individual switches after `--jobs`.

```bash
tests/run-test --jobs 4 --batch-generate --reuse-probe-rules --limit-ned \
    --keep-going --durations trial.jsonl tests/protocol/vdes/M20922VdesShared*.test
```

* `--batch-generate` runs `opp_test gen` once for distinct, identifier-safe names. Repeated names, ambiguous names or a failed extraction use individual generation. Separate categories keep same-named unit and module fixtures apart.
* `--reuse-probe-rules` copies Makefile rules between single-source probes in the same suite. Complex probes still run `opp_makemake`. Every fixture retains its own object files, library, simulator and working directory.
* `--limit-ned` omits INET examples, showcases, tutorials and test networks. Unit, AIS, JANUS and VDES fixtures also omit unused ARDORA scenarios and INET packages outside their radio dependencies. Omit the option when diagnosing a missing type. The launcher and receiver checks use the normal NED path.
* `--durations` records worker elapsed seconds and exit status in a new JSON lines file. Use `--longest-first trial.jsonl` to schedule previously slow successes first. Only the current command selects fixtures and repetitions.
* Replace `--durations` with `--profile` for generation, probe build, startup and simulation loop times with Bash 5. The wrapper adds overhead. A missing finish marker can be intentional in an error test. Batch generation precedes worker timing, so omit `--batch-generate` to measure individual extraction.

## Interpret the workflow summary

The **performance** artifact retains the current measurements and up to twelve previous distinct main commits. Focused and complete runs have separate histories. A dash means no comparable sample. Compare script medians only for matching environments and input hashes. Different output for the same benchmark inputs fails the report. Timing changes alone are advisory.

Build, receiver validation and native timings compare independently on the same runner CPU model, framework key and framework cache status. Input fingerprints include the command and relevant tracked files. A fixture edit invalidates the native comparison while preserving receiver comparisons. Build time covers ARDORA. Peak memory is the largest child process RSS. Summed worker seconds include overlap, so use phase wall time for turnaround.

Inspect `verification-release` and either `verification-debug` (focused) or both `verification-debug-1` and `verification-debug-2` (full) for fixture logs, `durations.jsonl` and compiler records. The first debug runner validates receivers. The full debug summary shows its setup, build and validation times. Native wall time is the longer of the two batch durations. Native CPU time and compiler counts sum both runners. The report requires matching CPU models and framework cache states on both runners for timing comparisons.

The family tables show median and nearest-rank 90th percentile fixture times. A warm native sample has at least 95% compiler hits. After six matching warm commits, the report compares median native wall time for the last three commits with the preceding three. A rise of 10% prompts review. It also flags two consecutive matching samples at least 20% above the preceding median when three or more older samples exist.

The setup table counts checkout of the two frameworks, package installation and ARDORA compiler cache restoration as one interval. A package fallback means the cached files were incomplete and the runner contacted the mirror. A compiler fallback means the runner restored a snapshot under a related key. The slowdown check compares setup times only when both cache states match.

To include queueing and setup, run `_scripts/ci-turnaround RUN_ID [RUN_ID ...]` with the GitHub CLI. Compare successful first attempts of the same selection and cache state. Setup includes the concurrent compiler restore. The restore column also counts it. Runner seconds sum parallel jobs.

## Build and cache choices

Ubuntu package lists and downloads include OpenSSL and expire weekly by key. An incomplete snapshot falls back to the mirror. Installation overlaps the two pinned source fetches and compiler cache restoration. A stalled fetch gets 15 seconds, then one fresh attempt with a 60-second timeout. The library keys include the installation path, installed dependencies, toolchain, runner image, architecture, mode, revisions and build flags.

Full verification uses `-Og -D_GLIBCXX_ASSERTIONS=1` for debug OMNeT++ and binds calls to functions defined inside INET at link time with `-Wl,-Bsymbolic-functions` in both modes. This preserves debug checks but can affect stepping and function interposition. Focused and local builds keep their original flags. A cold debug INET build without a compiler archive precompiles its header before starting parallel compilation.

Successful pushes and full runs on main save separate ARDORA compiler snapshots for each selection. When a job restores a compact snapshot, ccache also checks a small incremental archive tied to that snapshot and selection. Even an exact GitHub archive match can lack an object that ccache needs. For example, a change to one probe adds its new object to the incremental archive. The next run can recover that object while using the original snapshot for the rest. The secondary store is a directory on the runner. Its hits appear as `remote_storage_hit` in `ccache.txt` and count toward the compiler hit total. Inspect `build-compiler.log` and `native-compiler.log` for individual results.

A run with no compiler misses skips the upload. When the snapshot key changes, the job saves a fresh compact snapshot if at least five active objects came from outside the restored snapshot. Before saving, it drops entries unused for an hour. Otherwise, the job saves only the incremental archive.

The incremental archive is limited to 16 MiB, roughly the size of a focused release snapshot. If it grows larger, the job saves a compact snapshot when the key is new. GitHub keeps existing keys immutable, so the job skips an oversized upload on an exact match.

Run `_scripts/ci-prune-probes` to preview older snapshots eligible for deletion. Only `--apply` deletes them. It retains the newest two and the most recently accessed snapshot in each group.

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

[Uncoordinated sharing](../protocol/vdes/M20922VdesUncoordinatedSharing.test) checks 128 trials through the [service observations](../protocol/vdes/check-uncoordinated-sharing.py) printed by the probe. Disabling parameter and statistic recording reduced local debug CPU time from 48.07 s to 37.62 s and release from 15.13 s to 12.67 s. Each pair used one pass with the same compiled probe on a shared host. All 6,792 V55 lines and each trial's final event count matched. Remove the two recording overrides to inspect the full result files.
