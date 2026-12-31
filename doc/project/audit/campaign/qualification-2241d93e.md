# VDES coding and ramps, BPv7 cancellation and TCPCL peer limits

Fourteen more mandatory VDES decisions have verified observations. Three
previously had partial evidence. The other eleven became applicable when
the tests exercised additional encoder and baseband behavior. The new
producer cancellation path supplies partial evidence for BP5-098.

Of 746 mandatory decisions, 598 have verified observations, 10 have
partial evidence, 21 require a profile choice and 117 fall outside the
selected profiles. All seven [verification profiles](../../evidence/conformance/depth.md)
remain at survey depth. Use the [partial checks](partial-checks.csv) for
limits in current behavior and the [conditional checks](mandatory-checks.csv)
for unselected configurations.

## What does the VDES encoder cover?

The [independent polynomial comparison](../../evidence/model/vdes/constituents.md)
now covers all 31 Table 4 rows. Its 98 constituent blocks account for
451,500 paired input clocks and 588 termination clocks. The reference
checks both branches, each permutation and each puncturing pattern.
Link 34 emits 24,960 coded bits without tail bits. The encoder still
returns to its initial state. For ASM Links 4–7, changing a single input
bit changes the interleaved bit at a predicted position. These checks
cover V2E-065, V2E-066, V2E-068 and V3L-066.

The standalone puncturer exercises all 22 Table 6 patterns. Setting each
of 18 inputs separately gives 396 comparisons, including three systematic
copies in the worked examples. Each printed row defines a separate pattern.
The test crosses the branch boundary within that row. This covers V2E-079,
V2E-080, V2E-081, V2E-082 and V2E-086. The radio retains its existing set
of Link IDs. The standalone encoder also accepts non-byte-aligned inputs
at the exact Table 4 length.

The [ramp and spectrum comparison](../../evidence/model/vdes/qualification.md#ramp-timing-and-scrambled-spectrum)
covers V2E-021, V2E-049, V2E-050, V2E-109 and V3L-139. Each modeled
ramp lasts about 416.67 µs. Phase modulation on the rise leaves the 27
training symbols unchanged. At the mapper, the scrambled spectral peak
falls below the plain control for three repetitive payloads. These are
separate ideal traces. Receiver synchronization and measurements of a
radiated burst remain open.

## When can an originating producer cancel?

The [cancellation comparison](../../evidence/model/dtn/operating-policy.md#canceling-a-queued-transmission-bp5-098)
uses the producer gate and the admitted bundle identity. A waiting whole
bundle can be canceled before contact or after a size refusal. Only the
enabled and requested deletion report carries reason 3. The whole-bundle
report codec now recognizes that reason on receipt. Export queues decline
cancellation because their transfer format cannot preserve the duplicate
history left by deletion. The test verifies the exported waiting bundle. The producer runs also
check that both cancellations are included in the record balance.

UDP submission closes the cancellation window even when a local copy
remains. This keeps BP5-098 partial. [Protected fragment comparisons](../../evidence/model/dtn/fragment-security-order.md)
also remain partial. A modified suffix with a valid new CRC and the
original integrity block fails payload verification after the test
reconstructs the whole. Production declines these fragments before
verification.

## Which TCPCL exchanges completed?

The [independent TLS peer](../../evidence/model/dtn/tls-policy-review.md)
checks expired and future revocation lists and a signer whose key usage
omits permission to sign those lists. Both roles reject all three cases.
Repeated default-policy handshakes produce different key shares in
separate simulation processes. TC4-063 and TC4-080 still require broader
policy and within-process checks.

With [NASA HDTN v3.0.0](../../evidence/model/dtn/hdtn-qualification.md),
a 76-byte bundle requires two segments under a 75-byte limit and one
under a 76-byte limit. The comparison also changes which endpoint limits
the transfer. Both cleartext and server-authenticated TLS 1.3 sessions
complete. In each transport a wrong destination service still produces
a transfer acknowledgment and zero application deliveries. Further
peer recovery and mutual authentication coverage is needed for BP5-026.

## Next comparisons

1. Exercise cancellation of retained copies after commitment and define
   which distribution roles permit forwarding after local delivery.
   Keep the [allocation and reporting limits](../../evidence/model/dtn/operating-policy.md)
   in force. Reporting remains off by default and the reserved return
   capacity applies only to the opt-in simulation.
2. Select an accepting protected-fragment profile before implementing
   production reassembly. Preserve the CRC-valid modified suffix as a
   rejection control. For TCPCL, repeat peer authentication on reconnect
   within one process and compare policy changes separately.
3. For satellite VDE, select pilot placement, spreading and chip rate
   before comparing pulse shapes. The [service comparisons](../../evidence/model/vdes/service-boundaries.md)
   specify the additional station and traffic conditions for nine open
   decisions. Continue to exclude simultaneous indistinguishable grants
   under the coordinated network assumption.
4. Retain the [two mandatory source questions](qualification-cf910fa2.md#which-source-questions-affect-these-results)
   on AIS probability and satellite loss reporting. A successful replay
   cannot decide between interpretations of the source wording.

## Replay and controls

The [manifest](qualification-2241d93e.csv) records the
[tested revision](https://github.com/mgonzalezlopezudc/ardora/commit/2241d93e38382016bfb1acfee7521a6008cb3770),
fixture hashes and paired library hashes. Each build passed 203 DTN,
28 VDES and one AIS native runs across 27 fixtures plus 117 independent
TLS cases, a total of 349. The HDTN driver adds eleven exchanges per
build. The separate LTP contact and Spray-and-Wait regression fixtures
also passed in each mode.

Both modes rejected six deliberate changes with the expected diagnostic.
They alter the rise endpoint, swap two scrambler bits, shorten the Link 34
factor, drop a systematic copy in tail 0, change the canceling producer
and substitute deletion reason 4.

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
from campaign_controls import BURST_AND_CANCELLATION_CONTROLS, run_transfer_controls
with open('doc/project/audit/campaign/qualification-2241d93e.csv') as manifest:
    fixtures = [row['fixture'] for row in csv.DictReader(manifest)]
campaign.replay(fixtures, Path('out/qualification-2241d93e'), 3)
run_transfer_controls(Path('out/controls-2241d93e'), BURST_AND_CANCELLATION_CONTROLS)
END
```

For the two additional transport regressions use the same environment.

```bash
for mode in release debug; do
    MODE=$mode tests/run-test tests/protocol/dtn/BundleLtpContact.test \
        tests/protocol/dtn/BundleSprayWait.test || exit 1
done
```
