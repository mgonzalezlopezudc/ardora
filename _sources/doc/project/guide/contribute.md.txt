# Contribute a change

![The sender chooses between an emergency and a repeat due at the same time. Which packet reaches the peer?](../../src/chapter-art/photorealistic/a-choice-at-the-sender.svg)

An underwater transmitter has promised to repeat a measurement. Just as the
repeat comes due, an emergency reaches the front of the queue. The
transmitter sends a packet exactly on time. Did it keep its appointment?

In the JANUS acoustic [sender test](derive-tests.md), the emergency takes
the repeat’s place. A test that watches the clock alone passes even if the
wrong packet leaves.

Start a contribution by naming a decision like this one. Write down
the observation that would expose an error, then choose the module,
the peer and the smallest test that can produce that observation.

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

Run commands from the ARDORA root. For simulations, run `source ./setenv`
to load [matching framework builds](../../../COMPATIBILITY.md). Then
run `make -j4 MODE=release` for receiver validation or `make -j4 MODE=debug`
for native tests. Repeat the relevant ARDORA build after a C++ or message change.

| Command | What it covers |
|---|---|
| `make check-project` | Local project links and NED package checks using Python and uv |
| `make check-models` | Checks literal parameters and signals against both NED trees and looks for ambient time and random calls |
| `make check-manual` | Checks the manual and Sphinx references without generating API pages |
| `make validation` | Runs six receiver comparisons described in the [research guide](../../src/researchers-guide/validation.rst) |
| `MODE=debug tests/run-test tests/protocol/janus/JanusScheduledService.test` | Checks all 27 scheduling scenarios with debug libraries |
| `MODE=release tests/run-test tests/protocol/janus/JanusScheduledService.test` | Checks the same 27 scenarios with release libraries |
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

## Capture Qtenv screenshots and video

Always use the **Fusion** application style and its standard color palette
for Qtenv captures. In Qtenv preferences select Fusion and reset the
palette. A style override alone can retain desktop colors. For a repeatable
session on Linux, start in the example directory with a temporary home.
This leaves the desktop profile intact.

```bash
capture_home=$(mktemp -d)
cat > "$capture_home/.qtenvrc" <<'SETTINGS'
[General]
application-style=Fusion
application-reset-palette=true
SETTINGS
HOME="$capture_home" QT_STYLE_OVERRIDE=Fusion QT_FONT_DPI=96 \
  QT_AUTO_SCREEN_SCALE_FACTOR=0 QT_SCALE_FACTOR=1 \
  ardora --release -u Qtenv --result-dir="$capture_home/results"
```

Check the style and palette before recording. Keep the same display
scale, zoom, labels and window dimensions for paired runs. The network
canvas retains scenario colors.
