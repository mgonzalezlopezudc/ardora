# ARDORA standards assessment at a1d4a9a2

Of 746 mandatory decisions, **560 have verified observations**, 10 have
partial evidence, 58 depend on an unselected condition and 118 fall
outside the current profiles. Five more have verified evidence since
the [previous assessment](qualification-3c6d125b.md). The recommendation
to generate a requested forwarding report (BP5-037) also has direct
evidence for both outcomes. Across all levels of obligation, the
[ledger](observations.csv) now records 836 verified and 94 partial verdicts.

## What changed?

| Mandatory decision | Comparison and result | Limit |
|---|---|---|
| V5W-095 | [Satellite allocation](../../evidence/model/vdes/qualification.md#cancellation-and-replacement-with-outstanding-data) now accounts for a competing reservation made after feedback entered the queue. With 12 fragments outstanding, Message 13 field 5 equals one for continuation and zero for both cancellation and replacement. | A single satellite moves one session between channels 7 and 6. The network must still prevent indistinguishable simultaneous grants. |
| BP4-003 | [Deterministic CBOR](../../../../tests/protocol/dtn/BundleDeterministicCbor.test) compares emitted fields with independent width and checksum vectors, including fragments, extension blocks and administrative records. | The supported encoder supplies the framing around fixed security results. Received private block bytes pass through unchanged. |
| BP5-025 | [Adapter selection](../../evidence/model/dtn/profile-review.md#age-hop-count-and-forwarding) uses the same destination over UDP and TCPCL. Reversing the size limits reverses the successful adapter. With neither eligible the subject waits until expiry. | Size eligibility for a configured peer. Ranking two equally eligible paths remains open. |
| BP5-038 | A full acknowledgement and a [terminal refusal](../../evidence/protocol/bpv7/standards.md#final-tcpcl-refusal) each produce one requested forwarding assertion with reason zero and the correct outcome time. A storage refusal leaves the subject available. | One selected TCPCL path and a reserved UDP return contact. Retirement after Not Acceptable and status reporting both default to off. This simulation grants no deployment approval. |
| TC4-066 | Both roles reject [version 1 and 2 end certificates](../../evidence/model/dtn/tcpclv4-qualification.md#certificate-version-and-negotiated-parameters) before session initialization. A matching version 3 certificate succeeds. | The model explicitly checks the version. Legacy leaves also lack the required identity extension. |

## Replay and controls

The [manifest](qualification-a1d4a9a2.csv) records the inputs and library
hashes for [the tested revision](https://github.com/mgonzalezlopezudc/ardora/commit/a1d4a9a223349278255090323bc47a985d7f50ec).
Release and debug each passed 89 native DTN runs, 54 satellite runs and
82 independent TLS peer cases. These 225 runs per mode cover 14 native
fixtures and one driver. The other ledger entries retain their earlier
evidence.

Both builds rejected five [deliberate changes](../../enforcement/campaign_controls.py).
Reducing the only eligible UDP path MTU removed delivery. Changing the
expected report reason or disabling terminal retirement failed the report
or retention comparison. Encoding length 24 in a wider field with a
recomputed checksum changed byte 51. Delaying the competing ship's
request restored the old grant. Before the scheduler correction, the
on-time request also left the renewal field at one, conflicting with
the second ship's reservation.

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
from campaign_controls import FORWARDING_CONTROLS, run_transfer_controls
with open('doc/project/audit/campaign/qualification-a1d4a9a2.csv') as manifest:
    fixtures = [row['fixture'] for row in csv.DictReader(manifest)]
campaign.replay(fixtures, Path('out/qualification-a1d4a9a2'), 3)
run_transfer_controls(Path('out/controls-a1d4a9a2'), FORWARDING_CONTROLS)
END
```

## Next checks

Start with the three TCPCL [partial checks](partial-checks.csv).
For TC5-065, expose the point where a sender has submitted only part of
a segment to TCP. Observe a refusal there and confirm that the sender
completes that segment without starting another. Reuse that boundary for
the [conditional termination cases](mandatory-checks.csv) TC5-103 and
TC5-104. In parallel, review the remaining certificate policy rules
(TC4-063) and inventory the effective TLS parameters (TC4-080).
The accepted role purposes and negotiated groups narrow both reviews.

All seven [profiles](../../evidence/conformance/depth.md) remain at survey
depth. The remaining partial decisions include operating assumptions
and source questions that require evidence beyond another passing run.
