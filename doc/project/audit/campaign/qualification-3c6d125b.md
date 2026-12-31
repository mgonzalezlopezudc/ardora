# ARDORA standards assessment at 3c6d125b

Five more mandatory decisions have verified observations in the selected
profiles. Two previously had partial evidence and three were conditional.
Of 746 mandatory decisions, **555 are verified**, 13 are partial,
60 are conditional and 118 are outside the current profiles.

## Which comparisons changed the assessment?

| Decision | Observation | Scope |
|---|---|---|
| BP5-051 | [Conflicting ages](../../evidence/model/dtn/origination.md#local-clock-accuracy) reverse admission when the receiver changes clock policy. Equality is eligible and a replay does not extend expiry. | RFC 9171 §5.5 refers to the local clock. A sender trust list would test a different condition. |
| BP5-074 | [Two registrations](../../evidence/model/dtn/origination.md#registration-order) on one agent defer and abandon independently. An earlier byte-zero carrier keeps its place across reassembly. | Passive and disconnected services. Reconnection alone does not trigger dispatch. |
| V5W-075 | [Two-fragment sessions](../../evidence/model/vdes/qualification.md#satellite-fragment-boundaries) emit Types 30 and 32 at both ends of the interval. One further byte introduces Type 31. | One addressed pair A link in each direction, IDs 21 and 25. |
| V4A-193 | [Type bits](../../evidence/model/vdes/qualification.md#terrestrial-segment-types-and-transactions) remain zero at origination. The vessel decodes each substituted frame but only delivers type 0 to the unsigned service. | Types 2 and 3 are reserved. Type 1 tests the discriminator alone. |
| V4A-181 | Two interleaved shore downlinks carry distinct 14-bit IDs and deliver the right bytes to each vessel even across rollover. | A4-4.29 applies to concurrent transactions. The implementation serializes transfers to the same peer. Relayed IDs remain unassessed. |

The [observation ledger](observations.csv) also records seven related
recommendations and definitions. BP4-086 and BP4-087 concern origination
with an uncertain clock. BP1-011, BP1-012 and BP5-075 define
deliverability, abandonment and deferred order. V4A-189 and V4A-190
identify the unsigned segment and its transaction. The register now
covers 928 decisions with direct evidence, 830 verified and 98 partial.

## Replay

The [selection](qualification-3c6d125b.csv) records 92 successful runs per
build across ten fixtures at [the tested revision](https://github.com/mgonzalezlopezudc/ardora/commit/3c6d125b1e0139b5cb89282057bd8072e5c83302).
There are 78 BPv7 runs and 14 VDES runs. The five new fixtures account
for 18 runs. Each uses unconditional comparisons in both release and
debug mode. The [earlier assessment](qualification-1286fd74.md) records
the preceding test selection.

Build both modes with OMNeT++ 6.5.0 and INET 4.8.0. From the repository
root with the simulation environment active, choose a fresh output directory.

```bash
mkdir -p out/tmp
TMPDIR="$PWD/out/tmp" python3 -B - <<'END'
import csv
from pathlib import Path
import sys
sys.path.insert(0, 'doc/project/enforcement')
import campaign
with open('doc/project/audit/campaign/qualification-3c6d125b.csv') as manifest:
    fixtures = [row['fixture'] for row in csv.DictReader(manifest)]
campaign.replay(fixtures, Path('out/qualification-3c6d125b'), 3)
END
```

## Negative controls

Both builds rejected ten [deliberate changes](../../enforcement/campaign_controls.py)
at the expected comparisons. Forcing the clock to accurate changes
admission of the first expired timestamp. Removing abandonment retains
the wrong subject. Expecting subject 9 first exposes receipt order.
The radio checks reject an extra continuation in the expected sequence,
a different starting ID and a substituted type that never reached the
vessel. Four configuration checks reject IDs −1 and 16,384, a repeated
service and an unknown service.

Run just these controls with the same libraries and a fresh directory.

```bash
TMPDIR="$PWD/out/tmp" python3 -B - <<'END'
from pathlib import Path
import sys
sys.path.insert(0, 'doc/project/enforcement')
from campaign_controls import run_transfer_controls
run_transfer_controls(Path('out/controls-3c6d125b'))
END
```

## Next checks

Start with V5W-095 in the [conditional checks](mandatory-checks.csv).
Cancel and replace a grant while original data remains queued, then
compare the transmitted Message 13 field with a continuation.
For BP4-003 in the [partial checks](partial-checks.csv), compare CBOR
width transitions across all supported blocks and administrative fields.

All seven [profiles](../../evidence/conformance/depth.md) remain at survey
depth. Keep the two-satellite grant coordination requirement. Status
reports remain disabled by default. The opt-in return capacity study
supports simulation only and carries no deployment approval.
