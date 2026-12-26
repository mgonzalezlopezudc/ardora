# Standalone verification report

This report preserves the original 364-file survey. See the [subsequent
fixture review](../../../audit/conformance-current/fixture-refresh.md) for
the 407-file suite and the [current inventory](fixtures.csv) for the
comparisons present in each fixture.

Every one of the 364 native fixtures has a passing result in each mode
after targeted repairs. The [survey results](native-results.csv) combine
first attempts and focused reruns across working revisions. They do
not represent a clean run of the final tree. A release pass can leave
assertion-only comparisons unevaluated.

## What ran

| Mode | Workers | First pass | Failed | Files rechecked successfully | Sum of file times |
|---|---:|---:|---:|---:|---:|
| Release | 6 | 359 | 5 | 17 | 3,608.67 s |
| Debug | 5 | 355 | 9 | 21 | 3,715.72 s |

The survey executed `tests/run-test` separately for each file, with
`MODE` set and a 180 s timeout. File times include probe generation and
compilation. The release survey took 603.46 s on the clock. Concurrent
file times overlap. Empty recheck cells indicate no focused rerun in
this record. Paths distinguish four pairs of fixtures with identical
basenames. The temporary per-file logs used basenames and could overwrite
one another. The recorded statuses and durations used full paths.

The surveys began from the standalone sources at `963a251` with local
edits. Debug ran in a separate tree while fixes were being applied.
The final focused checks used `932a93e` plus local changes, OMNeT++
6.5.0 and INET source `fc85ff93b4e1494ed26a991b52deb6c7ee2b463c`.
Release included OSG and debug omitted it. The table identifies the
binaries used for the final receiver checks.

| Library | SHA-256 |
|---|---|
| ARDORA release | `876b1ebf60f5fd9b90485d4aaf80eda6c9f6b18e4c8f53cbcd1e9578a229b0a8` |
| INET release | `6d886b919dd28a7d0c8e5b2a2ee08fa3d2a65830376231143f77a0e83cba2de0` |
| ARDORA debug | `ea8d4b7c358f40c4ed2ad27a7706154a0d1f90c0d5cdf03f3003c3d235d694f3` |
| INET debug | `c6ffaef658b8f509a536d33a127e9d33abca509c254fa4ceb7c006b5657767c9` |

## What failed and why

Three mobility fixtures invoked the former integrated simulator in
follow-up checks. They now load the generated probe through ARDORA.
The JSON qualification test included an obsolete header and bundle
routing looked in INET for an ARDORA reference CSV. Correcting these
paths resolved all five release failures.

Eight debug failures traced to an unresolved AIS candidate snapshot
signal type. Registering the immutable class without a default constructor
and naming the concrete type in NED restored the observer and seven
binary-message scenarios.

The remaining debug failure exposed cancellation in scalar interference
power. In [case 9](../../../tests/protocol/ais/M13716AisGmskInterference.test)
the wanted burst continues after two interferers finish. Selecting
`ScalarMediumAnalogModel` explicitly in a release control reproduced a
minimum signal-to-noise-and-interference ratio (SNIR) of 2.44094 and
a physically impossible maximum of −5.03465 × 10¹⁶ at 0.250833333333 s.
The [AIS model](../../../src/ardora/physicallayer/wireless/ais/AisScalarMediumAnalogModel.cc)
resets the sum when the active count reaches zero on a noise-free band.
The fixture measured positive interference one simulation tick before
the last interferer ended and exactly zero from that boundary through
the end of the wanted reception. The maximum and mean returned to
positive infinity. The original
packet error probability reference of 0.055856001 still passed. Case 11
keeps both interferers and restores background noise. Its maximum was
16 dB in both modes. The reception and retuning fixtures also passed.

## Strength of the evidence

The [static inventory](fixtures.csv) finds assertion calls in 16 of 39
unit, 45 of 84 module and 73 of 241 protocol fixtures. Among these 134
files, 79 have only a standard-output match among the other checks
recognized by the scanner. Inspect the actual output and helper code
before relying on release coverage. An exception can guard setup and
a success banner can follow disabled assertions. Refresh the inventory
with `python3 doc/project/enforcement/fixtures.py --write` and review
the diff when changing tests. The survey CSV remains a historical record.

Focused checks now enforce selected acoustic gains, frame handling,
link budgets and overlapping receptions, AIS observations and interference,
and JANUS access and scheduling in release. Additional invariants remain
debug-only. The [qualification register](../evidence/qualification.md)
records the six receiver references checked separately in each mode.
In a temporary copy of the acoustic path loss fixture, changing the
expected gain at 1 km from 2.225000101546413 × 10⁻⁵ to 2 × 10⁻⁵
made the release check fail at the intended comparison.

The release [paired study](../../src/researchers-guide/comparisons.rst)
ran ten simulations. Its five paired differences averaged 30 percentage
points with an approximate 95% interval spanning zero. The 12-cell
[sensitivity grid](../../src/researchers-guide/validation.rst) gave a
0.48 ns span in travel-time-adjusted delay across the six full-delivery
controls. Both examples concern synthetic workloads. Repeating both
studies with the final release library reproduced the two summary JSON
files byte for byte.

## Repeat the checks

After loading the three environments, use a fresh output directory for
each mode. The [native runner](../../../tests/maritime/README.md#run-native-fixtures)
defaults to sequential execution and stops on a failure. Add `--jobs 2` to
the native command to match the workflow's concurrency. The local timing
above excludes framework builds and cannot predict GitHub Actions runtime.

```bash
work=$(mktemp -d)
for mode in release debug; do
    make validation MODE="$mode" OUTPUT="$work/validation-$mode" || exit 1
    python3 tests/maritime/maritime.py native --mode "$mode" --output "$work/native-$mode" || exit 1
done
```
