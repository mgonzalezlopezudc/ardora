# ARDORA profile assessment, 31 December 2026

**The next radio checks should distinguish which station owns a reservation
or grant.** A ship can follow a competing satellite's allocation and lose
the entire transfer. The AIS shore fixture excludes a station's own reserved
slots, leaving a different base station's reservations untested. Both
results are consistent with passing the existing checks.

This pass selected every fixture behind the [44 partial mandatory
decisions](partial-checks.csv), then added controls for the seven
[profile targets](../../evidence/conformance/depth.md) and four deliberate
changes to test inputs or expectations. The [results](qualification-2026-12-31.csv)
give the full run selection for each file. A blank decision field marks an
additional control. The [observation ledger](observations.csv) identifies
which cases within a selection support each verdict.

## What to address first

1. **VDE-SAT delivery.** In PeerIsolation runs 15 and 17 the ship sent
   42 fragments three times on channel 6. Neither satellite received a
   complete segment by the end of observation. Run 14 accepted a legitimate
   change to that channel. Run 16 rejected a more distant rival and delivered
   all 3,000 bytes on channel 7. A fix for V5S-036 must preserve both controls.
   The [receiver observations](../../evidence/model/vdes/qualification.md#can-another-satellite-change-an-active-transfer)
   explain why matching a training code and arrival window cannot establish
   who sent a grant. For V5S-004, keep loss status separate from requests
   for another retry until the meaning of the final report is resolved.
2. **AIS shore access.** In Binary8Fatdma case 18 the shore transmitter
   excludes two slots from its random access candidates. The reservation
   is its own. For I2C-085, deliver Messages 4 and 20 from another base with
   matching identity. Compare candidate membership and actual radio use
   inside and outside 120 nautical miles. Include authorized fixed access
   as a control under [M.1371-6 Annex 2 §3.3.4.3.1](../../evidence/model/ais/qualification.md#remaining-partial-evidence).
3. **BPv7 retention and reporting.** BundleLifecycle observes dispatch
   and forwarding holds for identified bundles. BundleReassembly observes
   delivery and aggregate storage. Complete one fragmented bundle while a
   second still has a gap and inspect each fragment's retention constraint
   (BP5-069, BP5-092 and BP5-093). The [reporting controls](../../evidence/model/dtn/origination.md#status-report-policy)
   show suppression by default and generation when enabled. BP5-006 still
   needs the deployment's assessment of request volume and return capacity.
4. **TCPCLv4 connection lifetime.** The independent peer exercised both
   roles through session termination. For TC4-058, reconnect to the same
   address with changed credentials and require a fresh identity decision.
   For TC4-126, check that a smaller segment limit rejected during a live
   transfer can take effect in a new session. Keep the
   [existing session controls](../../evidence/model/dtn/mandatory.md#paired-tls-evidence).

For JANUS, the coding and contention controls exercise baseline symbols
and fixed interference. The band-edge comparison checks the first adaptive
decision. Sustained changes in the noise background remain a separate
experiment. The ASM and terrestrial VDE controls check load thresholds,
continuation and retry timing within their configured channel profiles.

## Execution and limits

The simulation sources and test inputs match ARDORA `5d5be133c38ee6209d556d20a014948ecc8e8240`.
The [edition inventory and targets](../../evidence/conformance/status.md)
are recorded at `dd670d58`. The two builds used OMNeT++ 6.5.0 and INET
4.8.0. The [input manifest](inputs.sha256) identifies fixture dependencies.

| Selection | Files | Cases per build | Partial mandatory decisions |
| --- | ---: | ---: | ---: |
| AIS | 7 | 102 | 5 |
| ASM and terrestrial VDE | 3 | 15 | 0 |
| VDE-SAT | 5 | 45 | 2 |
| VDES mode dimensions | 1 | 1 | 0 |
| JANUS | 3 | 7 | 0 |
| BPv7 and native TCPCLv4 | 17 | 285 | 27 |
| Paired and independent TLS drivers | 2 | 22 | 10 |
| **Total** | **38** | **477** | **44** |

The 455 native runs and 22 TLS cases passed in each build. Each of the
four [negative controls](../../enforcement/campaign_controls.py) failed
at the intended comparison in both modes. The controls changed the AIS
manufacturer ID, moved a JANUS interferer inside the band, changed the
expected capacity of VDES Link 32 by one byte and delayed BPv7 injection
by 100 ms. These checks confirm that the selected comparisons can fail.
The replay leaves the 44 partial verdicts and achieved levels unchanged.

| Library | SHA-256 |
| --- | --- |
| Release | `b2042035c391f6f65b61465e5dca498a9e32980f0e2e04864bc77354d6bca797` |
| Debug | `775a7930c73aee58dcb7a51374475d10ad879aafcab27c6109229358f1972c1a` |

## Reproduce the selection

Use the [campaign environment](README.md#reproduce-and-maintain-the-register)
with both libraries built. From the project root, choose fresh output
directories. The runner executes each file's complete selector and checks
the TLS case order. The negative controls require their specific diagnostics.

```bash
source ./setenv
python3 - <<'PY'
from pathlib import Path
import sys
sys.path.insert(0, 'doc/project/enforcement')
import campaign

rows = campaign.records(campaign.CAMPAIGN / 'qualification-2026-12-31.csv')
campaign.replay([row['fixture'] for row in rows], Path('out/profile-replay'), 3)
PY
python3 doc/project/enforcement/campaign_controls.py out/profile-controls
```
