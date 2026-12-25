# ARDORA verification performance

For a quick check, run the receiver references and the six focused fixtures. For regression coverage, run the complete suite in debug and release. [GitHub Actions](../../.github/workflows/verification.yml) runs the focused selection on pushes to main and pull requests. The Monday 03:37 UTC schedule and a manual dispatch with `native=true` run all fixtures, including the focused six, once per mode. Both selections also check the project, manual, model sources, analysis scripts and receiver references.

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

Inspect `verification-debug` and `verification-release` for receiver evidence, fixture logs, `durations.jsonl` and compiler records. The family tables show median and nearest-rank 90th percentile fixture times. A warm native sample has at least 95% compiler hits. After six matching warm commits, the report compares median native wall time for the last three commits with the preceding three. A rise of 10% prompts review. It also flags two consecutive matching samples at least 20% above the preceding median when three or more older samples exist.

To include queueing and setup, run `_scripts/ci-turnaround RUN_ID [RUN_ID ...]` with the GitHub CLI. Compare successful first attempts of the same selection and cache state. Setup includes the concurrent compiler restore. The restore column also counts it. Runner seconds sum parallel jobs.

## Build and cache choices

Ubuntu package lists and downloads include OpenSSL and expire weekly by key. An incomplete snapshot falls back to the mirror. Installation overlaps the two pinned source fetches and compiler cache restoration. A stalled fetch gets 15 seconds, then one fresh attempt with a 60-second timeout. The library keys include the installation path, installed dependencies, toolchain, runner image, architecture, mode, revisions and build flags.

Full verification uses `-Og -D_GLIBCXX_ASSERTIONS=1` for debug OMNeT++ and binds calls to functions defined inside INET at link time with `-Wl,-Bsymbolic-functions` in both modes. This preserves debug checks but can affect stepping and function interposition. Focused and local builds keep their original flags. A cold debug INET build without a compiler archive precompiles its header before starting parallel compilation.

Successful pushes and full main runs save separate ARDORA compiler snapshots. Before saving, the workflow drops entries unused for an hour. It skips replacement of a compact snapshot for fewer than five compiler misses. Run `_scripts/ci-prune-probes` to preview older snapshots eligible for deletion. Only `--apply` deletes them. It retains the newest two and the most recently accessed snapshot in each group.
