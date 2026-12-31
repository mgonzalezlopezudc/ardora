# ARDORA standards assessment at 1286fd74

Twenty more mandatory decisions have verified observations. Thirteen
previously had partial evidence. Seven became applicable when the
review selected both supported endpoint schemes, two certificate
subject forms and specific VDES encoder modes. The [ledger](observations.csv)
now covers 918 decisions. Of the 746 mandatory decisions, 550 are
verified within scope, 15 are partial, 63 are conditional and 118
are outside the selected profiles.

## What changed?

| Comparison | Verified decisions | Evidence boundary |
|---|---|---|
| [CRC and endpoint representations](../../evidence/model/dtn/origination.md) | BP4-019, BP4-021, BP4-052, BP4-109, BP4-117 | X-25 is optional for plain whole primary and payload blocks. CRC-32C remains the default. The registry check covers the references for codes 1 and 2, paired with literal wire vectors. |
| [Age and hop limits](../../evidence/model/dtn/origination.md#whole-bundle-wire-options) | BP4E-014, BP4E-016, BP4E-018, BP5-033 | The agent can originate a single Age block under either timestamp policy and a Hop Count with a producer-selected limit. The two relay handoffs use zero transit delay. |
| [Reception failures](../../evidence/model/dtn/origination.md#malformed-blocks-and-deletion-reports) | BP5-058, BP5-060 | A malformed canonical block now elicits reason 8 when the primary is trustworthy and deletion reporting is requested and enabled. A private block in either order cannot trigger further reports. |
| [Status information](../../evidence/protocol/bpv7/standards.md#status-report-generation) | BP6-009 | The reader validates additional items while interpreting the four defined positions. The sender still writes four. |
| [Application receipt](../../evidence/model/ais/qualification.md#application-receipts) | I2N-158, A7E-278 | Two Class A stations distinguish a link acknowledgment from a separate Message 8 carrying the matching drill number. The receipt format belongs to the test service. |
| [Certificate subjects](../../evidence/model/dtn/tcpclv4-qualification.md#certificate-path-and-subject-controls) | TC4-067 | Both roles transfer a bundle with a matching subject alternative name when the Subject is empty or lacks a Common Name. The additional chain controls narrow the remaining TC4-063 review. |
| [Transmitter bit sequences](../../evidence/model/vdes/qualification.md#how-is-each-encoder-stage-checked) | V2E-056, V2E-098, V3L-069, V3L-130, V3W-011 | The departures cover twelve turbo modes, two Link 20 inputs and terrestrial uncoded ASM Links 1–3. The comparison ends before symbol mapping. |

Keep the earlier [operating limits](qualification-717ea396.md). The
satellite network prevents indistinguishable overlapping grants in the
qualified profile. BPv7 status reports remain disabled by default.
The opt-in return contact is a simulation assumption without deployment
approval.

## What remains?

The [partial checks](partial-checks.csv) contain ten BPv7 decisions,
three TCPCLv4 decisions, one AIS decision and one VDE-SAT decision.
Start with BP5-051 by comparing disagreeing nonzero timestamps and Age
values under an explicit clock policy. For BP5-074, select a delivery
failure action per registration and compare delayed reactivation across
the two actions. The [conditional checks](mandatory-checks.csv) cover
50 VDES, nine TCPCLv4 and four BPv7 decisions. Prioritize V5W-075 at
the start and end fragment capacity boundaries.

Two source questions prevent broader conclusions. [M.1371-6 Table 14](../../evidence/model/ais/source-review.md)
still gives an increment range that disagrees with the expression
above 100 candidates. [M.2092-2 §A5-3.11](../../evidence/model/vdes/qualification.md)
leaves the status of the last loss indication ambiguous when the retry
budget is exhausted. Seek clarification of both rules from ITU-R
before changing those verdicts. All seven [verification profiles](../../evidence/conformance/depth.md)
remain at survey depth.

## Replay

The [selection](qualification-1286fd74.csv) records the inputs from
[1286fd74](https://github.com/mgonzalezlopezudc/ardora/commit/1286fd741d5e8b6527bdac713e6d1d47cdc42dfe).
Each build passed 140 native runs across nine fixtures and 68 independent
TCPCL peer cases. The native runs comprise 121 DTN, 17 AIS and two VDES
runs. Separate controls in each build rejected a changed 24 ms Age vector,
an incorrect deletion reason expectation and acceptance of an unrelated
receipt. The [previous full replay](qualification-3dd5a24c.md) covers an
earlier revision.

Build both libraries after regenerating the bundle request message.
Recompile any external probes that construct that message. With the
simulation environment active, use a fresh output directory from the
repository root containing this report.

```bash
mkdir -p out/tmp
TMPDIR="$PWD/out/tmp" python3 -B - <<'PY'
import csv
from pathlib import Path
import sys
sys.path.insert(0, 'doc/project/enforcement')
import campaign
with open('doc/project/audit/campaign/qualification-1286fd74.csv') as manifest:
    fixtures = [row['fixture'] for row in csv.DictReader(manifest)]
campaign.replay(fixtures, Path('out/qualification-1286fd74'), 3)
PY
```
