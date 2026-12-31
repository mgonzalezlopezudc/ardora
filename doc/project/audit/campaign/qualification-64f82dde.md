# ARDORA standards assessment at 64f82dde

Of 746 mandatory decisions, **569 have verified observations**, 13 have
partial evidence, 46 depend on a configuration or role and 118 fall
outside the selected profiles. Nine gained verification since the
[previous assessment](qualification-a1d4a9a2.md). Four newly selected
VDES decisions have partial evidence. The [ledger](observations.csv)
records 847 verified and 97 partial decisions across all obligations.

## What changed?

| Mandatory decisions | Evidence | Scope |
|---|---|---|
| TC5-065, TC5-103, TC5-104 | A [paced sender](../../evidence/model/dtn/tcpclv4-qualification.md#local-write-boundaries) finishes a refused segment even with one byte left. Termination during a partial message closes TCP at the observed prefix, with no SESS_TERM inserted. | The fixture checks local TCP submissions, peer receipt and bundle retention. Pacing defaults to off. |
| TC4-114, TC4-125 | An omitted local ID has length zero. A two-second keepalive floor admits two and three seconds. One and zero produce Contact Failure. | These [options](../../evidence/protocol/bpv7/standards.md#tcpcl-sender-options) preserve the fixed remote ID. Mutual TLS still requires the advertised ID. |
| TC5-024 | A sender using the final 64-bit transfer ID completes the transfer and terminates for Resource Exhaustion with another bundle waiting. | The configured initial ID represents the consumed prefix of the ID space. |
| V2E-036, V2E-037 | [All 64 unmasked codewords](../../evidence/model/vdes/qualification.md#training-and-link-identification) match Table 2. Ten header modes and a synthetic zero-word control also match the mask and Table 3. | The bit model now uses satellite training on ASM Link 4. The field length follows Table 7. The general satellite omission rule remains a source question. |
| V2E-083 | [Six termination clocks](../../evidence/model/vdes/qualification.md#turbo-termination) match literal groups for fifteen blocks across twelve coded modes, including rates outside the worked cases. | The comparison stops before scrambling. |

The two training sequence definitions V2E-024 and V2E-025 have direct
evidence for the selected ASM modes. Training pairs and bit position
leave the modulated symbol checks V2E-030, V2E-031 and V2E-033 partial.
V2E-079 covers two copies in pattern 2e. No selected pattern emits three.

## What remains open?

1. Complete the [TLS policy checks](../../evidence/model/dtn/tls-policy-review.md)
   for certificate policy, revocation and enabled parameters. The independent
   peer confirms three TLS 1.3 suites and rejection of a TLS-1.2-only peer
   in both roles. TC4-063 and TC4-080 remain partial.
2. Extend independent TCPCL interoperability (BP5-026). Select a session
   extension or an unexpected-ID policy only for a profile that uses it.
3. Establish an applicable [protected fragment profile](../../evidence/model/dtn/profile-review.md)
   before claiming positive acceptance. Four literal fragment vectors and
   the rejection of a retained test integrity block narrow BP4-090 and
   BP6-048. Adding a security block to an already marked fragment is prohibited.
4. Compare the constituent turbo encoder outputs and the transmitted
   symbols with independent references. Keep the bit comparisons separate
   from claims about phase, pulse shaping and radiated timing.

All seven [profiles](../../evidence/conformance/depth.md) remain at survey
depth. Satellite grants still require network coordination to avoid
indistinguishable simultaneous grants. Status reports remain disabled by
default. Reserved return capacity is a simulation assumption only.

## Replay and controls

The [manifest](qualification-64f82dde.csv) links the
[tested revision](https://github.com/mgonzalezlopezudc/ardora/commit/64f82dde98ac6a97a0292ee9f63fa9fca064e480)
to the fixture selections and library hashes. Each build passed 124 native
DTN runs, four VDES runs and 89 independent TLS peer cases. These 217
runs per mode cover the listed fixtures. Other observations retain their
earlier evidence.

Ten [negative controls](../../enforcement/campaign_controls.py) produced
the expected diagnostics in both builds. Seven change the TCPCL chunk
size, peer prefix, expiry by one millisecond, keepalive floor, identity
advertisement, ID range or termination reason. The remaining three change
a fragment field count, the first Link 4 training bit and a Link 32 tail
bit. The last comparison identifies coded bit 1249 in the first clock.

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
from campaign_controls import WRITER_CONTROLS, run_transfer_controls
with open('doc/project/audit/campaign/qualification-64f82dde.csv') as manifest:
    fixtures = [row['fixture'] for row in csv.DictReader(manifest)]
campaign.replay(fixtures, Path('out/qualification-64f82dde'), 3)
run_transfer_controls(Path('out/controls-64f82dde'), WRITER_CONTROLS)
END
```
