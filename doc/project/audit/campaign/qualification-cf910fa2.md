# VDES baseband, TCPCL certificate policy and BPv7 operating limits

Fifteen more mandatory decisions have verified observations. All fifteen
concern the optional VDES transmitter. The campaign now verifies 584 of
746 mandatory decisions. Twelve have partial evidence, 33 depend on a
profile choice and 117 fall outside the selected profiles. These counts
describe simulations. All seven [verification profiles](../../evidence/conformance/depth.md)
remain at survey depth.

## What changed at the transmitter?

The [encoder comparison](../../evidence/model/vdes/constituents.md)
checks the two branches before puncturing. A fault in a symbol discarded
by the puncturer is invisible in the transmitted stream. Comparing both
branches with independent polynomial calculations exposes that fault.
Across 15 blocks in 12 modes, the test checks 37,928 paired data clocks
and 90 termination clocks. This verifies V2E-053, V2E-054 and V2E-059
through V2E-062 for the selected modes. Other Table 4 rows and a
three-copy termination case remain open.

The [baseband comparison](../../evidence/model/vdes/qualification.md#ideal-baseband)
follows training, Link ID and data through symbol mapping and pulse
shaping. It verifies V2E-030, V2E-031, V2E-033, V2E-034, V2E-046,
V2M-006, V2M-012, V2M-051 and V3L-008. The first three previously
had partial evidence. The test compares every symbol and complex sample,
six spectral points and interior matched-filter decisions. Enable
`encodeBaseband` for ASM Links 1–7 and terrestrial VDE Links 11, 17
and 19. The default packet model is unchanged. The samples exclude
ramps, radiated emissions and receiver performance. Satellite VDE
requires its own pilot and spreading rules.

## What can a TCPCL session establish?

Both roles now [check certificate policy](../../evidence/model/dtn/tls-policy-review.md)
when a TLS issuer requires explicit policy. A matching certificate
succeeds and a missing policy fails. Optional `tlsCheckCrl` requires
offline certificate revocation lists for the chain. Missing lists and
revoked leaf or intermediate certificates fail in this profile. The
default leaves revocation checking off. The paired tests also cover
directory name constraints and RSA authentication. Policy mapping,
list freshness and negotiated parameter coverage remain open for
TC4-063 and TC4-080.

The [independent HDTN comparison](../../evidence/model/dtn/hdtn-qualification.md)
checks the active cleartext role outside the managed TLS campaign.
An acknowledged transfer can still fail application delivery when
the destination service differs. Keep BP5-026 partial pending further
peer, transport and recovery coverage.

## Which BPv7 choices remain open?

A [retained block integrity block](../../evidence/model/dtn/fragment-security-order.md)
can authenticate the primary block and payload after the test restores
the original bundle. Production rejects both fragments before verification.
BP4-090 and BP6-048 require an applicable production role, a defined
processing order and a rejection check for corrupted reassembly.

The [operating comparisons](../../evidence/model/dtn/operating-policy.md)
show why administrative endpoint allocation needs a network inventory.
Both agents consume a report when they receive copies addressed to the
same node, even when one uses an explicit zero allocator. Distinct
allocator and node controls isolate delivery. For the opt-in simulation,
reserve three transmission opportunities and 366 framed bytes for three
reports, or four and 488 bytes for four. Reporting remains off by default.
BP4-077 and BP5-006 still require allocation and traffic assessments
before deployment.

## Which source questions affect these results?

The publisher lists [M.1371-6](https://www.itu.int/rec/R-REC-M.1371/en)
and [M.2092-2](https://www.itu.int/rec/R-REC-M.2092/en) as the current
editions. The edition check did not resolve either question.

* **I2C-073.** With 150 candidates, Table 14 gives an increment of
  100/150 of a percentage point. The printed minimum is one. The
  [AIS comparison](../../evidence/model/ais/behavior.md#random-and-fixed-access)
  follows the expression. A clarification must establish which rule
  takes precedence above 100 candidates.
* **V5S-004.** With no retries allowed, the ship still reports a lost
  burst and the satellite sends no retry. The [Type 29 masks](../../evidence/model/vdes/qualification.md#does-the-last-loss-report-request-another-retry)
  preserve status across subframes. The open question is whether a loss
  bit also counts as a request after exhaustion. The separate
  [coordinated grant profile](../../evidence/model/vdes/qualification.md#coordinated-satellite-grants)
  assumes the network prevents simultaneous indistinguishable grants.

## Replay and controls

The [manifest](qualification-cf910fa2.csv) identifies the
[tested revision](https://github.com/mgonzalezlopezudc/ardora/commit/cf910fa25f646c829c824b60aebb12a8158161d4),
inputs and library hashes. Each build passed 102 DTN, 27 VDES and
one AIS native runs across 18 fixtures, plus 107 TLS peer cases.
The 237 runs per build cover this selection. The HDTN driver has
separate prerequisites and adds five cases per build.

Each build rejected six deliberate changes with the expected diagnostic.
The [controls](../../enforcement/campaign_controls.py) alter a Link 4
identifier, a constellation label, pulse roll-off, an encoder block
length, the primary used to verify integrity and the expected recipient
of an administrative report.

Use OMNeT++ 6.5.0 and INET 4.8.0 with both ARDORA builds, OpenSSL and
`uv`. From the repository root in the active simulation environment,
choose fresh output directories for each replay.

```bash
mkdir -p out/tmp
TMPDIR="$PWD/out/tmp" python3 -B - <<'END'
import csv
from pathlib import Path
import sys
sys.path.insert(0, 'doc/project/enforcement')
import campaign
from campaign_controls import BASEBAND_AND_BP_CONTROLS, run_transfer_controls
with open('doc/project/audit/campaign/qualification-cf910fa2.csv') as manifest:
    fixtures = [row['fixture'] for row in csv.DictReader(manifest)]
campaign.replay(fixtures, Path('out/qualification-cf910fa2'), 3)
run_transfer_controls(Path('out/controls-cf910fa2'), BASEBAND_AND_BP_CONTROLS)
END
```
