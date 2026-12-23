# Contributing to ARDORA

Start with [the change workflow](guide/contribute.md). These chapters also
appear in the website’s Contributor’s guide. The [Developer’s guide](../src/developers-guide/ch-maritime.rst)
locates the implementation. [Compatibility](../../COMPATIBILITY.md) describes the
build and the differences from the integrated INET branch.

| Decision | Read |
|---|---|
| What behavior must survive a change? | [Scope](requirement/scope.md) and [ownership](design/architecture.md) |
| Why was the design chosen? | [Decisions](design/decisions.md) and [engineering requirements](rule/engineering.md) |
| How do I design a comparison? | [Researcher’s guide](../src/researchers-guide/index.rst) and [qualification register](evidence/qualification.md) |
| When can a reference change? | [Baseline review](guide/change-a-baseline.md) and [verification report](audit/verification.md) |
| What does my evidence establish? | [Scientific modelling](rule/scientific-modelling.md) and [model inventory](../../plan/pending/maritime-inventory.md) |
| What should fail if the change is wrong? | [Test design](guide/derive-tests.md) and [domain checks](domain/review.md) |
| How can I explain a difference? | [Gateway experiment](guide/experiments.md) and [research tools](../../tests/maritime/research.md) |
| What should a reviewer inspect? | [Review procedure](guide/review.md) and [known limitations](audit/limitations.md) |

## Find the evidence

[Standards archive checks](evidence/standard/archive.md) list the source pins, sample lookups and unresolved AIS references.

[Claim coverage](evidence/claim-coverage.md) connects selected requirements to
executable checks. The [regression suite](../../tests/maritime/README.md)
explains broader selections. The maturity dashboard reads the model inventory
directly, so update that file when a model's supported scope changes.

Records inherited from INET describe the revision and configuration under
test at the time. This includes headers marked “current”, feature names,
commit IDs and CI runs. Local source links point to the corresponding ARDORA
files. Links to framework code and former project procedures preserve the
[extraction snapshot](https://github.com/mgonzalezlopezudc/inet/tree/ef94929e863362c38c09483343cd15b94ec61b4e).
Use the revision in the record for exact historical reproduction. Record new
standalone results separately with both library identities.

The organization and test methods draw on the
[INET project documentation](https://github.com/inet-framework/inet/tree/fc85ff93b4e1494ed26a991b52deb6c7ee2b463c/doc/project).
Keep proposals in [plans](../../plan/pending/), decisions with their rationale
in design or model records, and user instructions in the manuals.

## Check a change

Run these checks at the ARDORA root. Use uv for the project, manual and
showcase checks. Point `INET_ROOT` at the upstream checkout for model checks.

| Command | Scope |
|---|---|
| `make check-project` | Local Markdown links and headings, example paths in current guidance, NED packages, explicit imports and includes with local counterparts, fixture inventory, runner and checker tests |
| `make check-models` | Literal C++ parameter and signal lookups against the combined NED vocabulary and common calls to wall clocks and external random sources |
| `make check-manual` | Sphinx structure and references without a simulator |
| `make check-showcases` | Python regression tests for AIS analysis, vehicle cooperation, underwater ranging, VDES network studies and benchmark comparisons |
| `make benchmark-scripts` | [CPU time, elapsed time and peak memory](../../tests/maritime/README.md#benchmark-the-python-scripts) for AIS analysis and the VDES fleet study on Linux |
| `make docs` | Local HTML manuals and generated NED and C++ reference |
| `make validation` | Six receiver comparisons with logs, input snapshots and a JSON report |

The static checks skip external URLs and wildcard imports. A name match
cannot establish which component owns a parameter, whether a signal
carries the declared type or what a dynamically constructed name resolves
to. Verify those properties with the model running.

The [verification workflow](../../.github/workflows/verification.yml)
runs the project, manual, model and showcase checks, receiver comparisons and six
native fixtures for pull requests and pushes to main. The Python job saves
the benchmark report as the `script-benchmarks` artifact. The simulation jobs
run up to two [native fixtures](../../tests/maritime/README.md#run-native-fixtures)
at a time. Select `native` on a manual run for the full selection in both build modes. Review the
[measured costs and limits](audit/verification.md) before increasing the
default workload.

Simulation jobs restore separate compiler caches for OMNeT++ with INET and
for ARDORA with its test probes. Debug and release use separate entries.
The workflow always configures, builds and runs the checks. On a cache miss
the compiler rebuilds the affected objects. Only successful pushes to
`main` populate the caches. To assess reuse, compare the `ccache` statistics
in the dependency build and the ARDORA job step with the elapsed build times.
