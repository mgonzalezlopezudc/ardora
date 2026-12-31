# ARDORA standards assessment at 717ea396

The [focused replay](qualification-717ea396.csv) verifies five further
mandatory decisions. The network must assign distinct training codes
to the two visible satellites. Keep BPv7 status reports disabled by
default. The opt-in simulation establishes the capacity needed for two
specific bursts and gives no deployment approval.

## Results and limits

| Decision | Observation | Scope |
|---|---|---|
| [I2C-019](../../evidence/model/ais/qualification.md#switching-between-channels) | The shore station excludes the occupied interval and switching slots on either channel. | One-, two- and three-slot random access. Run 22 exposed a missing guard for one-slot starts. |
| [V5S-036](../../evidence/model/vdes/qualification.md#coordinated-satellite-grants) | The ship rejects a rival allocation and accepts a change from the selected satellite with either code assignment. | Fixed SS0 and SS1, correlation 0.9 and 250 ns delay tolerance. Identical grants on a shared code still redirect the ship. |
| [BP5-055](../../evidence/model/dtn/lifecycle.md) | Reception is pending before decoding. Rejecting a two-byte prefix releases that hold without disturbing the queued control. | UDP and direct bundle admission. |
| [BP5-092](../../evidence/model/dtn/lifecycle.md#local-fragment-reassembly) | Only the byte-zero carrier exposes the reconstructed payload before delivery, even when it arrives last. | Two overlapping or incomplete fragment sequences with deferred delivery. |
| [BP5-096](../../evidence/model/dtn/lifecycle.md) | Deletion clears the applicable dispatch, forwarding, segmentation and reassembly holds. | CRC rejection and expiry with separate live controls. |

The AIS correction changes the shore candidate set. In the fixed-access
restart tests the new reservation now uses a different slot so its
switching interval cannot mask expiry of the original reservation.
The BPv7 changes expose the start of reception and allow inspection of
the assembled payload. The satellite and return contact cases configure
existing behavior.

Two comparisons remain partial. For [I2C-073](../../evidence/model/ais/source-review.md)
all 147 starting counts agree with the Table 14 expression, which conflicts
with the printed minimum above 100 candidates. For [BP5-006](../../evidence/model/dtn/origination.md#reserved-return-capacity)
three and four dedicated return opportunities carried 261 and 348 bundle
bytes respectively. Removing the last opportunity in either case left
the deletion report unsent.

Of 746 mandatory decisions, 530 are verified within scope, 28 are partial,
70 are conditional and 118 are outside the profiles. The [remaining partial
checks](partial-checks.csv) cover 21 BPv7, three AIS, three TCPCLv4 and
one VDE-SAT decision. The [seven depth declarations](../../evidence/conformance/depth.md)
remain at survey.

## Reproduce the comparison

At [717ea396](https://github.com/mgonzalezlopezudc/ardora/commit/717ea396c39e206347736a5e0597922c9c5c0b90)
each build passed 208 runs across 12 fixtures, comprising 84 AIS, 93 BPv7
and 31 VDE-SAT runs. The [manifest](qualification-717ea396.csv) records
the selections, associated decisions and hashes of each fixture and loaded
library. The [previous full replay](qualification-3dd5a24c.md) predates
the intervening performance changes. Results for other fixtures belong
to that earlier assessment.

With both builds available and the simulation environment active, run
the following from the repository root containing this report. Use new
output directories. All 14 [negative controls](../../enforcement/campaign_controls.py)
produced the expected diagnostic in each build. The six additional controls
alter the switching boundary, probability denominator, reconstructed bytes,
reception length, rival code or last return opportunity.

```bash
python3 -B - <<'PY'
import csv
from pathlib import Path
import sys
sys.path.insert(0, 'doc/project/enforcement')
import campaign
with open('doc/project/audit/campaign/qualification-717ea396.csv') as manifest:
    campaign.replay([row['fixture'] for row in csv.DictReader(manifest)], Path('out/focused'), 3)
PY
mkdir -p out/tmp
TMPDIR="$PWD/out/tmp" python3 doc/project/enforcement/campaign_controls.py out/focused-controls
```
