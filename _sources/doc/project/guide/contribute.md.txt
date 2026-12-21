# Contribute a change

Write down the decision your change affects and one observation that
would disprove your expectation. For example, a JANUS emergency at the
head of the queue can cancel a scheduled repeat and transmit at the same
instant. In the [sender test](derive-tests.md), seeing the repeat’s data
after an emergency cancellation would expose a fault. Departure time
alone cannot distinguish the two packets.

## Before editing

1. Reproduce the current behavior. Record both library revisions, build
   mode, configuration, run number and any local changes.
2. Locate the [owner](../design/architecture.md) and select the affected
   [requirements](../requirement/scope.md). Identify the closest existing
   fixture and a control that should remain unchanged.
3. For work spanning several modules, put a short plan in `plan/pending/`.
   State the constraint, alternatives, selected behavior, exclusions and
   the evidence needed at each step. Split work where an intermediate
   behavior can be tested independently.

## Add a model

Choose a node that can host the model and trace an input through to its
consumer. Reuse an existing socket, radio or mobility interface where it
expresses the contract. Describe the units, valid range and default of
each new NED parameter. Define how invalid inputs fail and what happens
to pending events on shutdown. Keep scenario choices in the INI file.

Add a [focused test](derive-tests.md) and an example when users need
a new configuration. Explain the supported behavior in the user guide,
extension points in the developer guide and the basis for quantitative
claims in `doc/project/evidence`.

## Choose a check

Run commands from the ARDORA root. For simulations, load OMNeT++, INET
and ARDORA in that order and use matching builds of both libraries.

| Command | What it covers |
|---|---|
| `make check-project` | Local project links and NED package checks using Python and uv |
| `make check-models` | Checks literal parameters and signals against both NED trees and looks for ambient time and random calls |
| `make check-manual` | Checks the manual and Sphinx references without generating API pages |
| `make validation` | Runs six receiver comparisons described in the [research guide](../../src/researchers-guide/validation.rst) |
| `MODE=debug tests/run-test tests/protocol/janus/JanusScheduledService.test` | Checks scheduling with assertions enabled across 24 runs |
| `MODE=release tests/run-test tests/protocol/janus/JanusScheduledService.test` | Runs all 24 scenarios with explicit deadline checks in runs 1 and 6 |
| `make check` | Builds ARDORA and runs the three demonstration pairs |
| `python3 tests/maritime/maritime.py select` | Lists native selections without executing them |
| `make docs` | Rebuilds the manuals and API references, replacing `out/docs` |

Choose checks that exercise the change. The demonstration pairs omit many
models. For a release comparison use explicit checks that still execute
when C++ assertions are disabled. Keep side effects outside assertions.

If the loader reports an unresolved OpenSceneGraph symbol, check which
INET build supplied `features.h` at compile time and which library
`INET_ROOT` selects at launch. Rebuild ARDORA against the intended INET
feature set before interpreting any simulation output.
