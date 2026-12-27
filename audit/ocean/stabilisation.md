# Phase 1 review of underwater sensing and communications

The fixed scenarios remain reproducible after correcting stale observations,
missing field validity checks, two timing boundaries and a duplicate
transfer response. The pilots still have the limits in the
[U31–U40 programme](../../plan/pending/maritime-u31-u40.md). The next
networking work can use these controls to isolate the effect of on-air
control messages.

## Scope and evidence

The [hosted verification of d8d0d3d7](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52143980071)
passed all seven jobs. Three independent reviews examined the committed
sensing and management, peer and transfer, and receiver and JANUS changes
against the [U17–U30 plan](../../plan/pending/maritime-u17-u30.md) and
the pilots. Verification of the corrections used local changes over that
revision, OMNeT++ 6.5.0 and INET d32fbda9. The original measurements
[over a10da33c](README.md#reproduction-record-27-december-2026) describe a
different working tree.

| Packages | Failure or risk | Discriminating check |
|---|---|---|
| U17, U24, U30, U37 | A 10 m acoustic path produced an alert acquisition at 12.176666666667 s with picosecond resolution. The wire timestamp cannot represent it, so the run aborted. | [Alert test](../../showcases/livingocean/test_alert.py) checks the first representable instant, 12.176666667 s, the exact received record and the unchanged 15 s regular sample. The same rounding applies to a late restart. |
| U17, U37 | Release builds could encode nonfinite numbers and unknown units. The estimator duplicated binary64 decoding. | [Numeric fixture](../../tests/unit/OceanMeasurement_1.test) round-trips all four units and rejects unsupported codes, NaN, infinity and noncanonical negative zero on input. Encoding normalizes signed zero. |
| U18, U20, U21, U23, U31–U33 | A local transmission starting at the right boundary of a listening window could erase the preceding detection. | [Three clock ticks](../../showcases/oceanaccess/README.md#listening-and-locating-an-event) exercise starts at 15.209999, 15.210000 and 15.210001 s. Only the first suppresses the detection. Clock, access and routing replays retain the original outputs. |
| U19, U27, U34 | Checking only the number of draws and cached agreement could miss an incorrect modem decision. | [Imported receiver](../../tests/module/ImportedAcousticPer_1.test) uses a separate MT19937 at seed 85. The first draw of 0.620374 separates flat and faded frames. All 14 runs passed per build. [JANUS](../../tests/protocol/janus/JanusEnvironmentalRequest.test) retains the six request cases. |
| U22, U25, U28, U38 | A repeated progress bitmap cancelled a live timeout. A pause between bursts could be mistaken for link loss. | [Scripted feedback](../../tests/module/OceanTransfer_1.test) failed at 2.1 s on the old library. Repeated partial or full progress now leaves the timer armed. A terminal verified reply remains valid. [Blackout](../../tests/module/OceanTransferBlackout.test) observes the failed fallback and distinguishes expiry at 7 s from a single 600-byte delivery at 12.836024484 s. Power and docking summaries are unchanged. |
| U26, U39 | A translated management request can look correct without applying a change. | [Management replay](../../showcases/livingocean/test_management.py) verifies the four replies, one effective change and actual acquisition times. Networked CoAP and ISO object conformance remain open. |
| U29 | A temperature outside declared validity bounds could enter interpolation as a real reading. | [Field tests](../../showcases/livingocean/test_field.py) cover inclusive endpoints, invalid contributing corners, gap recovery, conflicting bounds and coordinate rejection. The Monterey extract is unchanged. |
| U35, U36, U40 | A late local observation replaced a newer value while forwarded copies used acquisition order. | [Cache tests](../../showcases/livingocean/test_cooperative.py) deliver a 9 s observation after the 10 s observation. Both cache modes retain four covered points and zero error. Geometry ambiguity and the 48-station collision controls still pass. |

## Architecture decisions

* Keep wire validation and decoding in [MarineNumericReading](../../src/ardora/applications/maritime/MarineNumericReading.h).
  The estimator borrows a packet during a gateway signal, then retains
  only the value and acquisition time. The sink still selects the unit.
  Local and forwarded cache updates share one newer-only rule in replay.
* Make the acquisition scheduler responsible for choosing an encodable
  instant. The codec keeps rejecting fractional nanoseconds, so timestamps
  never claim a measurement happened earlier than it did.
* The detector owns its sampling interval. A transmission starting at
  the right endpoint belongs to the next interval. Retaining the
  previous end time handles an earlier overlapping transmission even
  when a new one starts at the boundary.
* The transfer sender owns progress and retry state. The bearer probe
  only chooses a link. Progress must add a segment before it cancels
  a timer. The receiver can verify or reject an object without adding
  a segment. The scripted fixture exercises duplicate feedback on
  one interface. It does not inject a delayed packet from an old
  interface after a successful switch.

## Repeat the checks

Use the [ocean runner](../../tests/maritime/README.md#underwater-programme)
with matching libraries. Each build passed 22 Living Ocean tests,
48 access trials plus three expected configuration failures, and the
existing device, transfer, parity, receiver and docking comparisons.
The two summaries had SHA-256
`0f9b1353e2af35a0dd1d9eac0810d42e789458cc51a74a7e206d61897997403b`.
Compared with the preceding summary, only the access count changed,
from 45 to 48. The five event fingerprints and the 29-row CSV stayed
unchanged. Removing a case or repeating a log entry in each of eight
summary groups caused eight rejections. Release and debug agreement
alone would miss a case omitted in both builds.

Run the ten targeted native fixtures separately from the repository root.

```bash
source ./setenv
for mode in release debug; do
    MODE="$mode" tests/run-test --jobs 3 \
        tests/unit/{OceanMeasurement_1,MarineObservationBatchFormat_1,AcousticPerTable_1}.test \
        tests/module/{OceanTransfer_1,OceanTransferBlackout,ImportedAcousticPer_1,AcousticTwoBandInvalidLength}.test \
        tests/protocol/oceanaccess/{OceanAccess,OceanControl}.test \
        tests/protocol/janus/JanusEnvironmentalRequest.test || exit 1
done
```

The [measured phase replay](modems.md#what-the-recordings-support)
again found 26 failures in 4,554 later Red 1 windows and none in 3,465
later Black windows. Keep the predictor offline. These records cannot
establish packet error rates. Optional MIoT builds were outside this
rerun. See the [earlier compatibility checks](transfer.md).
