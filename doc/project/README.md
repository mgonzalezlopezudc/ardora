# Contributing to ARDORA

The ship’s log says the transfer succeeded. The operator ashore has no
reading. Both logs can be right, and you can reproduce the discrepancy by
changing one port number.

Follow the [observation through the gateway](design/architecture.md). Find
the point where a confirmation heads back to the ship and the reading
continues towards the operator. Which of those paths does your test
exercise?

Use [the change workflow](guide/contribute.md) to turn such an
observation into a test and choose the evidence to keep. These
chapters also appear in the website’s Contributor’s guide. For the
implementation see the [Developer’s guide](../src/developers-guide/ch-maritime.rst).
Check [compatibility](../../COMPATIBILITY.md) when working from an
older INET scenario.

| Decision | Read |
|---|---|
| How do I reuse OMNeT++ and INET across checkouts? | [Build ARDORA](../../README.md#build-ardora) and [check the selected libraries](../../COMPATIBILITY.md#reuse-a-build) |
| What behavior must survive a change? | [Scope](requirement/scope.md) and [ownership](design/architecture.md) |
| Why was the design chosen? | [Decisions](design/decisions.md) and [engineering requirements](rule/engineering.md) |
| How do I design a comparison? | [Researcher’s guide](../src/researchers-guide/index.rst) and [qualification register](evidence/qualification.md) |
| When can a reference change? | [Baseline review](guide/change-a-baseline.md) and [verification report](audit/verification.md) |
| What does my evidence establish? | [Scientific modelling](rule/scientific-modelling.md) and [model inventory](../../plan/pending/maritime-inventory.md) |
| What should fail if the change is wrong? | [Test design](guide/derive-tests.md) and [domain checks](domain/review.md) |
| How can I explain a difference? | [Gateway experiment](guide/experiments.md) and [research tools](../../tests/maritime/research.md) |
| How should I design a diagram or figure? | [Diagrams and figures](guide/diagrams-and-figures.md) and [Qtenv capture rules](guide/contribute.md#capture-qtenv-screenshots-and-video) |
| What should a reviewer inspect? | [Review procedure](guide/review.md) and [known limitations](audit/limitations.md) |

## Find the evidence

Browse [standards by edition](evidence/standard/README.md) or use the
[standards inventory](evidence/standard/inventory/README.md) to
trace a source rule through the selected statements, protocol features,
checks and model results. The [profile summary](evidence/conformance/status.md)
separates verification targets from recorded verdicts.
The [conformance campaign](audit/campaign/README.md)
tracks current observations, remaining work and how to reproduce the checks.
The [v0.1.0 conformance assessment](audit/conformance-v0.1.0/README.md)
records the findings for that release.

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
[INET project documentation](https://github.com/inet-framework/inet/tree/v4.8.0/doc/project).
Keep proposals in [plans](../../plan/pending/), decisions with their rationale
in design or model records, and user instructions in the manuals.

## Check a change

Run these checks at the ARDORA root. Use uv for the project, manual and
showcase checks. Model checks need `INET_ROOT` pointing to INET sources.
For simulations, load the [shared installation](../../README.md#build-ardora)
and build the mode you need in this checkout. Receiver validation defaults
to release and [native tests](../../README.md#add-a-debug-build) to debug.

After a change, select the smallest set of fixtures or scenarios that
exercises it. ARDORA runs independent fixtures, receiver checks and
campaign cases in parallel by default. The [worker policy](../../tests/maritime/performance.md#choose-a-worker-limit)
starts with the physical cores available to the process and reduces the
limit when CPU or memory is constrained. Set `ARDORA_JOBS_VERBOSE=1` to see
which limits apply. A single simulation still uses one worker. Set `ARDORA_JOBS=2` to leave room for other work, or use `--jobs 1`
on a runner to debug in sequence. For receiver checks use `make validation JOBS=1`.
Use `make -j4 MODE=debug` for a direct build with four compilation jobs.
Mutation checks and probes that invoke Make internally inherit Make’s job
limit or use automatic detection. Set `ARDORA_BUILD_JOBS=2` to override
that limit independently of the simulation workers.

| Command | Scope |
|---|---|
| `make check-project` | Local Markdown links and headings, example paths in current guidance, NED packages, explicit imports and includes with local counterparts, fixture inventory, runner and checker tests |
| `make check-models` | Literal C++ parameter and signal lookups against the combined NED vocabulary and common calls to wall clocks and external random sources |
| `make check-manual` | Sphinx structure and references without a simulator |
| `make check-showcases` | Python regression tests for AIS analysis, vehicle cooperation, underwater ranging, VDES network studies and benchmark comparisons |
| `make benchmark-scripts` | [CPU time, elapsed time and peak memory](../../tests/maritime/README.md#benchmark-the-python-scripts) for AIS analysis and the VDES fleet study on Linux |
| `make docs` | Local HTML manuals and generated NED and C++ reference |
| `make validation` | Six receiver comparisons with logs, input snapshots and a JSON report |

The static checks skip external URLs and wildcard imports. Finding a name in a
file tells you that the name exists. Run the model to check which module owns
a parameter, what type a signal carries and which object a name built at run
time identifies.

The [verification workflow](../../.github/workflows/verification.yml)
runs the project, manual, model and showcase checks and receiver comparisons.
The Python job saves the benchmark report as the `script-benchmarks` artifact.
When a pull request or push changes only the manual or the four
[maritime test guides](../../tests/maritime/performance.md), verification
runs the documentation, Python and source archive checks. Use a manual
dispatch for fresh simulation results and a performance report.
Other pull requests and pushes to `main` run 15 focused fixtures unless the
[changed paths](../../_scripts/ci-native-selection) require the full suite
or the base commit is unavailable.

Full runs exercise all regular [native fixtures](../../tests/maritime/README.md#run-native-fixtures)
and five [mutation checks](../../tests/maritime/README.md#check-whether-a-defect-is-detected)
in debug and release. Select `native` to request this coverage manually.
The Monday schedule expands the campaign to 39 faults per mode and runs
the long simulations in release. Review the [measured costs and limits](audit/verification.md)
before increasing the default workload.

### How GitHub Actions reuses builds

The workflow pins [OMNeT++ 6.5.0](https://github.com/omnetpp/omnetpp/commit/ccd51e11a4abcb2052cdccfb9e3ae8e02c6a389f)
and [INET 4.8.0](https://github.com/inet-framework/inet/commit/d32fbda99f64004f9797f40da6626b1b390cf033).
GitHub Actions matches the release commits, build mode, runner image,
architecture and workspace path. It also checks the compiler and linker
versions, the packages requested by INET, and the OpenSSL and C/C++ library
packages. Changes to unrelated packages leave the cache available.
On a hit, **Restore OMNeT++ and INET** restores the tools, libraries and
generated files over the source checkouts. The job skips **Build OMNeT++ and INET**.

On a miss, the job builds both frameworks with `ccache`. A separate compiler
cache serves ARDORA and its test probes. Both paths build ARDORA and run the
same checks. Only successful pushes to `main` populate these caches.
