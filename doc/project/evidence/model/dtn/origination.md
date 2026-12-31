# BPv7 origination, endpoint matching and report defaults

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 profile](../../protocol/bpv7/standards.md), [observation ledger](../../../audit/campaign/observations.csv)

The bundle protocol agent (BPA) emitted the expected security blocks
for all three configured whole-bundle protection modes. The receiving
agent delivered the application data with the matching key and refused the
same protected bytes with a different key. Separate checks verified IPN
endpoint matching across packed and separate component encodings, and
showed that all four modeled status report types are disabled by default.

## Whole-bundle wire options

[BundleOriginOptions](../../../../../tests/protocol/dtn/BundleOriginOptions.test)
submits plain data at 1 s with a 256 ms lifetime. Runs 0 and 4 request
`useCrc16` for the primary and payload. The mutable extension blocks keep
CRC-32C. In the separate [codec test](../../../../../tests/unit/BundleEncoding_1.test)
the complete X-25 items are `42 31 5d` and `42 e6 0e`. The initial
`42` is the CBOR header for two bytes. It participates in the checksum
while the two value bytes are zero.

Runs 1, 2 and 4 carry one Bundle Age block. Run 1 uses the configured
clock. Run 2 sets `zeroCreationTime` without asking for an Age block.
Run 4 also requests one explicitly. In both zero-time runs the next
request, one millisecond later, gets sequence 1. The timestamped runs
use sequence 0 at the new millisecond.

The probe passes the prepared bytes directly to the next agent at 23 ms
and 24 ms after creation. Transit time is zero. At 256 ms all three
agents prepare the same Age value. For the last agent the value is
24 ms received plus 232 ms of residence. Repeated preparation leaves
the stored initial value unchanged. The first identity expires at 257 ms
and the second at 258 ms. The [UDP cases](../../../../../tests/protocol/dtn/BundleFormat.test)
separately observe actual adapter submissions.

Before the first valid request the producer tries hop limits 0 and 256.
Neither occupies a queue entry or consumes a sequence number. In run 3
the next relay declines to forward again at limit 1. In run 4 the limit
stays at 255 as successive handoffs carry counts 1, 2 and 3. The wire
options apply to plain whole data without scheduled routing, replication
or queue export. Existing producers retain the default CRC-32C format.

## Local clock accuracy

[RFC 9171 §5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.5)
asks whether the processing node can trust its own clock.
[BundleLocalClock](../../../../../tests/protocol/dtn/BundleLocalClock.test)
presents the same inputs to the two receiver configurations at DTN time
1,001 ms. Every subject has a 10 ms lifetime.

| Creation time (ms) | Bundle Age (ms) | Accurate clock | Uncertain clock |
|---:|---:|---|---|
| 900 | 8 | Already expired | Eligible for two more milliseconds |
| 1,001 | 11 | Eligible at arrival | Already expired |
| 1,002 | 10 | Future creation time refused | Eligible only in the arrival millisecond |
| 1,001 | Absent | Eligible at arrival | Age unavailable, admission refused |

For the first subject, two milliseconds of residence bring the Age
to exactly 10 ms. The agent can still prepare a forwarding copy and
release a separate local subject on activation. Replaying the original
bytes leaves the first expired instant at 1,004 ms. The
[zero-time controls](../../../../../tests/protocol/dtn/BundleTrafficPared.test)
cover the other reason for requiring Age.

The same agent originates at simulation time 1 ms and twice at 13 ms,
after the first identity has expired. With an uncertain clock the wire
carries creation time zero, Age zero and sequences 0, 1, 2. The accurate
control emits creation times 1,001, 1,013, 1,013 with sequences 0, 0, 1.
The comparison covers one agent lifetime. It makes no claim about
restoring counters in a new simulation.

## Registration order

[BundleRegistrationPolicy](../../../../../tests/protocol/dtn/BundleRegistrationPolicy.test)
offers the same two kinds of payload to a deferring service and an
abandoning one. Run 0 starts with passive registrations. Run 1 disconnects
active consumers. Neither reactivation nor a repeated offer revives an
abandoned subject. A fresh request succeeds on the restored service.

The deferring registration receives byte zero of subject 10 before
whole bundle 9. Subject 10 finishes last, yet its carrier arrived first.
Subject 7 initially supplies only the suffix, so its place comes from
the later arrival of byte zero. The resulting order is **10, 9, 7, 5**.
This distinguishes carrier receipt from sorting by identity or by
completion time. Expired subjects leave the queue, and an incomplete
carrier cannot delay a later deliverable bundle. These cases exercise
[RFC 9171 §§5.7 and 5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.7)
for one registration per local endpoint.

## Security blocks at origination

At 1 s the producer requests delivery of one byte, `aa` in hexadecimal.
The source agent identifies the new bundle by its source endpoint and
creation timestamp `[2000, 0]`, where 2000 is DTN milliseconds and 0 is
the sequence number. The destination UDP adapter captures the bundle
before passing it to the receiving BPA. The fixture compares the complete
datagram with an independent vector and then checks the result at the
application gate. A different first key byte is the only change at the
receiving agent in the negative run for each mode.
[BundleSecurityOrigination.test](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test)

| Runs | Wire security block | Result compared against the independent vector |
| --- | --- | --- |
| 0–1 | Block Integrity Block (BIB), context 1, target `[1]` | HMAC-SHA-384 over the payload with scope 7. Both primary and payload carry CRC-32C. |
| 2–3 | BIB, context 1, targets `[0, 1]` | Two distinct HMAC-SHA-384 results in target order. The primary has eight fields and CRC type zero. |
| 4–5 | Block Confidentiality Block (BCB), context 2, target `[1]` | AES-128-GCM ciphertext and authentication tag with scope 7. The primary carries CRC-32C, the ciphertext payload has CRC type zero, and the BCB sets the replication-in-every-fragment flag. |

In BPSec, a target is identified by its block number. The primary block
has implicit number zero, the payload has number one, and the security
block in each of these bundles has number two. The two-target BIB makes
the correspondence between targets and results observable. Its first
HMAC covers the primary, while the second HMAC covers the payload under
its context's canonical input rules. Reversing those results or using
the security block's own number would change the wire vector. The
vectors also check that the target list is nonempty, its numbers are
distinct and present, and the context identifier is an unsigned CBOR
integer. Together these observations address R9172-006 through
R9172-015 for the configured modes.
[RFC 9172 §§3–4](../../standard/rfc/rfc9172/catalog.md),
[RFC 9173 §§3.7 and 4.7](https://www.rfc-editor.org/rfc/rfc9173.html#section-3.7)

The producer uses one preconfigured peer and fixed whole-bundle targets.
The flags in the BCB establish the required wire representation for a
payload target. Fragment forwarding and reassembly of protected bundles,
extension target selection and security policy across different peers
remain outside these runs.

## Matching endpoint identities

The endpoint probe offers each independent wire image to all three
receiving agents through the same admission interface a convergence
adapter uses. The agents have administrative identifiers `ipn:100.0`,
`ipn:1.100.0` and `ipn:1.101.0`. The first pair differs by allocator
and the second by node number. Each addressed agent interprets the two
forms of its administrative record, reporting the correct subjects. The
other two agents retain each envelope for forwarding and return its
original bytes when asked to prepare it for transmission.
[BundleIpnEndpointMatching.test](../../../../../tests/protocol/dtn/BundleIpnEndpointMatching.test)

The first agent also has service `ipn:0.100.1` configured. Registering
as `ipn:100.1` activates that service. It receives the exact application
byte from both the packed and separate component encodings. Changing
only the service number to 2 causes local refusal. These cases address
R9758-012 and R9758-013 at endpoint selection and local delivery.
BP4-077 has partial evidence from the three distinct, administratively
assigned identities. Assignment remains a deployment responsibility
and the fixture does not test duplicate configuration.
[RFC 9171 §4.2.5.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.5.2),
[RFC 9758 §6.4](../../standard/rfc/rfc9758/catalog.md)

The reference requirement in BP4-052 applies to scheme registry
entries. The IANA registry gives code 1 to `dtn` and code 2 to `ipn`,
both with RFC 9171 as the BP utilization reference. RFC 9171
§4.2.5.1.1 defines parsing, interpretation and encoding for `dtn`.
RFC 9758 §§5–6 update those rules for `ipn`. This is a registry and
specification check.
[IANA Bundle Protocol URI Scheme Types](https://www.iana.org/assignments/bundle/bundle.xhtml#bundle-protocol-uri-scheme-types),
[RFC 9171 §§4.2.5.1 and 9.6](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.5.1),
[RFC 9758 §§5–6](https://www.rfc-editor.org/rfc/rfc9758.html#section-5)

## Status report policy

The default configuration suppresses reception, delivery and deletion
reports while the corresponding actions still take place. The relay
admits three subjects under both policies. The enabled run admits three
additional administrative records, one per requested report. In the
TCPCL comparison, runs 1 and 2 both observe a transfer acknowledgment
and the exact destination delivery. With default settings the source
BPA delivers zero bundles to its administrative endpoint. Explicit
enablement results in one administrative delivery and the corresponding
forwarding indication after the full acknowledgment. Together these
cases cover BP5-005 across the four modeled report types.
[BundleReportDefaults.test](../../../../../tests/protocol/dtn/BundleReportDefaults.test),
[BundleTcpReconnect.test](../../../../../tests/protocol/dtn/BundleTcpReconnect.test)

### Reserved return capacity

BP5-006 remains partial. In this opt-in simulation the relay reserves
one UDP submission every 100 ms from 1 s up to the exclusive end of the
return contact. The 1 Mbit/s link has 1 ms propagation delay and no
competing traffic. The return peer checks each report's subject and
assertion and receives it before the next pacing opportunity. Each
report occupies 87 bundle bytes, excluding lower-layer headers.

| Run | Contact end | Generated | Received | Bundle bytes received |
|---|---:|---:|---:|---:|
| 0, defaults | 4 s | 0 | 0 | 0 |
| 1 | 4 s | 3 | 3 | 261 |
| 2 | 1.2 s | 3 | 2 | 174 |
| 3 | 1.3 s | 3 | 3 | 261 |
| 4 | 1.3 s | 4 | 3 | 261 |
| 5 | 1.4 s | 4 | 4 | 348 |

Run 2 excludes the deletion report scheduled for 1.2 s. Run 3 restores
that opportunity. Runs 4 and 5 also request reception reporting for
the forwarded subject. The deletion report again needs one more
opportunity. Reserve three opportunities for this three-report burst
and four for the larger burst. These measurements give no deployment
approval. All report types remain off by default.

RFC 9171 permits enablement only after the risk
of excessive traffic has been deemed acceptable and leaves the assessment
mechanism to the deployment. ARDORA provides separate flags to enable
each report type. The probes exercise the flags and their effects on the
simulated traffic. Evidence for the separate risk determination would
require a deployment policy tied to the configured report types, expected
request volume and reverse-contact capacity.
[RFC 9171 §5.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.1)

## Open processing requirements

| Decisions | Implementation boundary |
| --- | --- |
| BP5-017, BP5-018, BP5-047 | An exact local endpoint match invokes the registration policy. Exercising disavowal of membership and exclusion of self during subsequent forwarding requires a model that can forward after a local delivery procedure. Final forwarding failure while still a destination member is also unevaluated. |
| BP5-098 | [Queue cancellation](operating-policy.md#canceling-a-queued-transmission-bp5-098) applies before transport commitment. A retained copy after submission still cannot be canceled. |

## Malformed blocks and deletion reports

In [BundleHopLimitReport](../../../../../tests/protocol/dtn/BundleHopLimitReport.test)
run 24 a private block requests reporting and deletion. The enabled relay
returns two reports with reason 11. In runs 35 and 36 an invalid CBOR
type precedes or follows that block. The same relay submits only the
reason-8 deletion report at 0.6 s. The retained subject, data submission
and application delivery counts are all zero. Run 34 checks a payload
numbered zero. A damaged primary in run 37 leaves no trustworthy
report destination, and run 38 disables deletion reporting. Neither
elicits a response. These observations cover plain whole bundles with
a supported nonzero creation timestamp.

See the [lifecycle checks](lifecycle.md) for reception, deletion and reassembly.

## Reproduce the paired run

From the repository root with OMNeT++ 6.5.0 and INET 4.8.0 built in
both modes, run the four selected fixtures.

```bash
export OMNETPP_ROOT="$HOME/omnetpp-6.5.0"
export INET_ROOT="$HOME/workspace/inet-4.8.0-osg"

for mode in release debug; do
    MODE="$mode" .agents/skills/ardora-simulation/scripts/with-ardora \
        tests/run-test --jobs 2 \
        tests/protocol/dtn/BundleSecurityOrigination.test \
        tests/protocol/dtn/BundleIpnEndpointMatching.test \
        tests/protocol/dtn/BundleReportDefaults.test \
        tests/protocol/dtn/BundleTcpReconnect.test || exit
done
```
