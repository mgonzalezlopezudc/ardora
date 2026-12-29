# ARDORA reference candidate qualification

**A vessel could stop sending supplemental AIS reports too early.**
The new tests distinguish two causes. Extra scheduling calls gave the
most recent heading too much weight. A sample exactly 5° from the
mean also left the recovery timer running. The corrected model uses
elapsed time for the circular mean and requires a continuous period
below 5° for recovery. See the [radio observations](evidence.md#ais).

This candidate builds on `bccdb26f` on 29 December 2026. Its
[standards assessment](evidence.md) distinguishes new observations
from the historical grades. The [research results](#research-results)
describe a field comparison and a synthetic warning study.

## Verification

The native runner checks every selected filename and exit code and
requires one pass with no skips per fixture. Each supplementary TCPCL
script exercises eight cases. The fault campaign is separate from the
regression suite. All eight controls passed and all eight faults failed
at the intended comparisons in each build.

| Selection | Release | Debug |
|---|---|---|
| Unit fixtures | 46/46 | 46/46 |
| Module fixtures | 92/92 | 92/92 |
| Protocol fixtures | 302/302 | 302/302 |
| Long fixtures | 3/3 | 3/3 |
| TCPCL two-node negotiation | 8/8 | 8/8 |
| TCPCL wire peer | 8/8 | 8/8 |

The project, offline standards, model and showcase checks passed.
The guide now links the freshness, confirmation and fidelity exercises
in chapters 43–45 to the monitoring mission in chapter 49. The manual
check, browser preview and complete NED, C++ and Sphinx builds passed.
On this installation the first NED generation failed with an SWT
thread-access error. Running `OMNETPP_DISABLE_DEADLOCK_DETECTION=1 make docs`
completed the documentation build.

Two exports of the same candidate tree matched byte for byte. Checking
the extracted contents against Git verified every file and executable
mode. A release build in a fresh directory without Git metadata passed
all 12 tutorial scenarios and five protocol fixtures covering the turn,
recovery, environmental request, LTP contact and designated ASM access.

## Before moving the AIS implementation

The same 14 protocol fixtures passed in release and debug, with no
skips. They exercise Class A entry, reporting, course changes and
assignment precedence, autonomous migration, intentional mobile reuse,
local, pending shore and rollover reservations, shore allocations and
Message 8 ITDMA, FATDMA, arbitration and mobile allowance. These
fixtures exercise the interfaces between the responsibilities being
separated.

Four release examples in `examples/ais` provide an independent event
comparison. For run 0 of each configuration the simulator computed
the following fingerprints with ingredients `tplx`. The first run used
a placeholder expectation to obtain the value. The next two runs
required a match.

| Configuration | Baseline fingerprint |
|---|---|
| MixedFleet | 8a47-88cc/tplx |
| ShoreControl | 5f0a-9fbf/tplx |
| BinaryBroadcastFatdma | b29e-5831/tplx |
| BinaryBroadcastRatdma | 27ed-73cf/tplx |

## What changed in AIS

All four release comparisons passed immediately after the move and
again after the [course correction](evidence.md#ais). Before that
correction, all 100 function bodies matched when compared across
the seven translation units independently of their order.
The comparison normalized the new class qualification of three
helpers, `frameSlot`, `hasPosition` and `distanceNm`. The module still
owns the timers, radio state, callbacks and event dispatch. Its
[header](../../src/ardora/linklayer/ais/AisMac.h) declares the shared
helpers and frame duration privately.

To trace a transmission, follow the
[report schedule](../../src/ardora/linklayer/ais/AisMacReports.cc)
or [application submission](../../src/ardora/linklayer/ais/AisMacApplications.cc)
into [candidate selection](../../src/ardora/linklayer/ais/AisMacCandidates.cc).
The latter consults [reservations](../../src/ardora/linklayer/ais/AisMacReservations.cc).
[Renewal](../../src/ardora/linklayer/ais/AisMacRenewal.cc) maintains
periodic opportunities, while [shore control](../../src/ardora/linklayer/ais/AisMacShore.cc)
deals with allocations and regions. Signal names are unchanged.
Static registration order across translation units can change, so the
four fingerprints are evidence for the selected runs only.

All three long fixtures passed in each build. They cover a day of AIS
operation, terrestrial VDE renewal and DTN gateway recovery.

## Research results

The [Askö comparison](../ocean/calibration/README.md) held out an entire
deployment. A pooled predictor transferred better than fixed directed
link probabilities. The frame version and duration differ from the
ARDORA profile, and failures lack whole-frame SNIR. No packet error
parameters were fitted. A calibration run needs matched version 4
transmissions and a listening and interference record even for misses.

[Observatory IX](../ocean/ix/README.md) compares warning decisions on
identical synthetic receipts. Across 640 held-out deployments the
adaptive rule minimized equally weighted misses and unmatched warnings
in all eight settings with separated bias pulses. The fixed triple won
all eight with persistent bias. The fixed pair maximized recall.
These are conditional rankings for a single synthetic sector.

## Standards and fixture changes

The [candidate comparison](https://github.com/mgonzalezlopezudc/ardora/blob/0e1ff35fd6cc3df61f5194b995539a1619c2627f/audit/qualification/changes.csv)
traces all 178 decisions back to the evidence at `ae4dd94f`. The
[independent reassessment](../reassessment/README.md) examines the
102 requirements whose evidence changed by the candidate revision.
Of those, 54 cite a changed fixture or supplementary script directly,
while 48 depend on a changed helper. The review covers 10
AIS, 58 VDES, 22 BPv7 and 12 TCPCL requirements. The new JANUS request
has no historical ID. Its cases are in the
[current coverage ledger](../../doc/project/evidence/model/janus/coverage.md).
Read the [case-by-case findings](evidence.md) before using any of the
historical grades. The review preserves V55 as partial, U01 as unresolved
and the six profile exclusions.

The [working comparison](changes.csv) includes subsequent edits such
as the longer JANUS chat reservation in J09. These bring the number of
requirements citing changed inputs to 110, including the additional
JANUS busy-slot checks for J14.

The [mutation runner](../../tests/maritime/mutations.py) applies one
change per private build, after requiring a passing control. Each
case needs the expected diagnostic and test verdict. A build error
or a crash cannot count as detection.

| Fault | Distinguishing observation |
|---|---|
| `turn-sampling` | Equal weights for irregular samples lose the last supplemental AIS report. |
| `ignored-reservation` | Omitting one station changes the observed candidate priorities. |
| `ais-allowance` | Reducing the per-frame allowance from 20 slots to 19 loses one transmission. |
| `counter` | Multiplying the unsupported-band count by ten breaks the recorder comparison. |
| `hop-limit-255` | Rejecting limit 255 removes the relay submission in case 44. |
| `deadline` | Delaying the JANUS repeat by one nanosecond changes the departure vector. |
| `peak` | Selecting the last equal satellite peak changes the winning sample. |
| `ack-expiry` | Treating equality as expiry changes the short-data result at the ACK deadline. |

## Reproduce the reference candidate

Use the [Linux build instructions](../../README.md#build-and-run-on-linux)
with OMNeT++ 6.5.0 and INET 4.8.0. The checks here use the OSG build of
INET at `d32fbda99f64004f9797f40da6626b1b390cf033`. Both build modes of
INET must be available. In a checkout, the following commands compare
the evidence with history and create a source archive for a chosen
revision. The exporter uses the Git tree, so save changes in that tree
before exporting. It excludes other working files.

```bash
python3 audit/qualification/compare.py
_scripts/reference-archive HEAD > ../ardora.tar.gz
sha256sum ../ardora.tar.gz
```

The archive contains a single `ardora/` directory. Extract it into an
empty directory and change to that root. The command below uses the
same framework locations as the build instructions. The runner records
the exported tree ID and library digests. It cannot tell whether the
extracted sources were edited. Verify the archive checksum before use.
The inventory comparison needs Git history and the offline standards
check needs the local standards corpus.

```bash
set -e
export OMNETPP_ROOT="$HOME/omnetpp-6.5.0"
export INET_ROOT="$HOME/workspace/inet-4.8.0-osg"
source ./setenv
work=$(mktemp -d)
for mode in release debug; do
    make -j2 MODE="$mode"
    python3 tests/maritime/maritime.py native --batch --jobs 4 \
        --mode "$mode" --output "$work/native-$mode"
    python3 tests/maritime/maritime.py resilience --jobs 2 \
        --mode "$mode" --output "$work/long-$mode"
    python3 tests/maritime/mutations.py --mode "$mode" --output "$work/faults-$mode" \
        --fault deadline --fault peak --fault counter --fault turn-sampling \
        --fault hop-limit-255 --fault ack-expiry --fault ignored-reservation --fault ais-allowance
    python3 doc/project/evidence/model/dtn/verify_tcpcl_tls.py --mode "$mode"
    uv run --with cryptography python doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py \
        --mode "$mode" --startup-timeout 60
done
python3 tests/maritime/maritime.py tutorial --mode release --output "$work/tutorial"
```

The wire peer needs the Python `cryptography` package. Twice under load,
the debug simulator was still loading NED files after eight seconds
and the peer timed out in `accept()`. The optional 60 s wall-clock
allowance applies only while waiting for the loopback connection or
published port. The default remains eight seconds. Negotiation, byte
comparisons, closure checks and exchange deadlines remain unchanged.
