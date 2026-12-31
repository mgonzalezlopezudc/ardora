# BPv7 and TCPCLv4 conformance campaign

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 profile](../../protocol/bpv7/standards.md), [fixture ledger](coverage.md)

The administrative receiver refused a valid bundle when the enclosed
record used a type defined only for BPv6. Correcting that behavior also
changed the expected outcome for a combined status report when the
receiver supports only one of its two assertions. Both envelopes now
count as delivered, with no report action. The receiver continues to
reject a damaged envelope.

## Administrative reception

[RFC 9713 §§2 and 4.1](../../standard/rfc/rfc9713/catalog.md) distinguish
two decisions. A bundle agent validates the envelope, including its
checksums and lifetime. A local administrative element then decides
whether it can process the record. The registry identifies type 1 as a
BPv7 status report and type 2 as a BPv6 custody signal. This profile
accepts type 1 for interpretation.

The [registry probe](../../../../../tests/protocol/dtn/BundleAdministrativeRegistry.test)
supplies five independent wire images through the TCPCL admission
interface of an intermediate agent and the destination. Before the correction, release run 0 failed
at 1 s on the second intact envelope. Its record had the same fields as
the positive control except for the type code. Each envelope has a
separate sequence number and valid CRC-32C values.

| Record | Strict decoder | Agent result with delivery reports enabled |
|---|---|---|
| Type 1 delivery assertion | Accepted | One delivery indication identifying the subject |
| Type 2 with the same fields | Unsupported | Envelope delivered and record ignored |
| Truncated type 1 timestamp | Malformed | Envelope delivered and record ignored |
| Private type 64640 | Unsupported | Envelope delivered and record ignored |
| Type 1 with an empty report array | Malformed | Envelope delivered and record ignored |

Runs 0 and 1 count five administrative deliveries each. Disabling reports
in run 1 suppresses every indication. Each corrupted CRC causes refusal
before the intact copy arrives. Replaying each accepted identity returns
a duplicate, the one-record store ends empty and no local record enters
the forwarding queue. These observations cover R9713-001 through
R9713-004 for this profile.

A second failure surfaced when the probe checked scheduled forwarding.
The relay prepared an exact copy of the BPv6-only record for transmission,
but the route selector parsed the record again and returned no routing
metadata. The selector now reads only the envelope. For all five inputs,
the probe compares the relay's outgoing bytes against the original vector
and checks its scheduled destination, byte count and expiry at 2.001 s
before handing those bytes to the destination. This exercises the
interfaces used by the transport adapters. The probe does not send an
opaque record over a simulated link.

The [UDP experiment](../../../../../tests/protocol/dtn/BundleHopLimitReport.test)
checks a combined record. Case 31 delivers two assertions carrying
status times of 1050 and 1090 DTN ms. In cases 32 and 33 one
assertion is disabled. Local policy ignores the combined record as a
unit. The old refusal check failed in case 32 after the correction.
Each case now requires one administrative delivery and zero envelope
refusals, alongside the original indication checks.

## Creation and expiry

The [three-agent experiment](../../../../../tests/protocol/dtn/BundleCreationLifetime.test)
uses a 1000 ms epoch offset. Requests arrive at 1.000000, 1.000100,
1.000999 and 1.001000 s. The expected pairs of DTN milliseconds and
sequence number are (2000, 0), (2000, 1), (2000, 2) and (2001, 0).
The reset uses the permission in RFC 9171 §4.2.7. The probe checks the
producer results and complete encoded bytes at each agent.

All four bundles have a 9 ms lifetime. At 1.002 s the probe passes each
wire image through a relay with a 3 ms local residence cap and then to
an uncapped agent. It checks the stored deadlines before any operation
that could purge the store.

| Simulation time | Relay with cap | Origin and next agent |
|---|---|---|
| 1.004999 s | Four live copies | Four each |
| 1.005000 s | No live copies | Four each |
| 1.009999 s | No live copies | Four each, including three at age 9 ms |
| 1.010000 s | No live copies | Only the fourth copy at each agent |
| 1.011000 s | No live copies | No live copies |

The cap is exclusive. The on-wire lifetime stays at 9 ms. These
observations isolate local retention from protocol expiry. The test
calls the admission interface directly and therefore makes no claim
about network transit or acknowledgement timing.

## Direct requirements

The table covers the 52 BPv7 decisions in the
[original assessment](../../../audit/direct-requirements/assessment.csv).
Each number in the first column has the prefix `BP4-`. A range includes
both ends. A single wire vector provides bounded evidence for fields
that occur together.

| Decisions | Fixture and runs | Observation or boundary |
|---|---|---|
| 013, 014, 030 | [BundleFlagAdmission](../../../../../tests/protocol/dtn/BundleFlagAdmission.test) 0 | The decoder distinguishes unsupported bit 5 from a non-shortest integer and a duplicate number. The agent refuses all three. It selects discard under §4.1. Normalization and application acknowledgements are outside this policy. |
| 023, 024, 026, 028, 029, 032, 033, 035 | [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) 0 | Compare administrative, anonymous and named sources, fragmentation permission and the four report flags. Valid anonymous syntax does not imply local anonymous origination. |
| 025, 036–039, 045, 046 | BundleFlagAdmission 0 | One plain control plus 55 primary and 60 payload variants toggle every reserved or unassigned bit separately. The agent preserves raw masks and complete forwarding bytes. The local whole-bundle encoder sets only bit 2 in the primary and zero payload flags in the creation experiment. Other extension encoders need their own checks. |
| 027, 082, 099, 100 | BundleEncoding_1 0 and BundleCreationLifetime 0 | Compare nine-field and eleven-field primary blocks, fragment extent, two timestamp items and wire lifetime. |
| 031 | [BundleDeliveryReport](../../../../../tests/protocol/dtn/BundleDeliveryReport.test) 20–21 | With bit 6 set, reception and delivery carry times 3001 and 4250 ms. Both omit the optional time when the flag is clear. |
| 040, 042, 047, 048 | BundleEncoding_1 0 | Toggle the canonical report bit on Age and payload blocks for named, anonymous and administrative sources, including an unknown bit. |
| 043, 044 | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) 21–24 | Compare retention, removal, deletion and combined flags on an unsupported private block. |
| 081, 118 | BundleEncoding_1 0 and BundleFormat 5 | Missing Age with a zero timestamp is malformed. With Age present, the handoff incorporates elapsed residence time. |
| 083–085, 101–104 | BundleCreationLifetime 0 | The three-agent observations above check counter reset, equality, deletion and the scope of a lifetime override. |
| 086, 087 | [Agent clock](../../../../../src/ardora/applications/dtn/BundleProtocolAgent.cc) | The originator requires a positive epoch offset and uses simulation time. An inaccurate originator and a never-resetting counter fall outside that profile. Zero-time input remains a separate receive case. |
| 088, 092, 093, 096–098, 113–116 | BundleEncoding_1 0 | A literal whole-bundle example fixes version, endpoints, flags, CRC type, byte-string form and one application byte. |
| 094, 095 | BundleFormat 32 and [BundleProtectedCrc](../../../../../tests/protocol/dtn/BundleProtectedCrc.test) 0–6 | An intact, validated integrity block covering primary and payload permits the missing primary CRC. Payload-only coverage, missing protection and corrupted protected fields prevent delivery. A plain bundle with CRC is the positive control. |

## Conditional profiles and TCPCLv4

The [scope inventory](../../standard/inventory/applicability.csv)
separates endpoint schemes, extension processing, fragmentation,
reporting and transport roles. Select the corresponding role before
applying a verdict. The following cases establish specific observations
for cleartext TCPCLv4.

| Fixture and runs | What the comparison can distinguish |
|---|---|
| [Tcpclv4Stream](../../../../../tests/protocol/dtn/Tcpclv4Stream.test) 0–1 | Independent framing vectors in two read modes. |
| [BundleTcpSession](../../../../../tests/protocol/dtn/BundleTcpSession.test) 0–49 | Active and passive peers, session initialization, segmentation, transfer ID and cumulative acknowledgement length. Case 18 rejects an unknown acknowledgement, 19–20 distinguish optional and critical session extensions, 27 and 29 exercise missing headers, 45 checks invalid acknowledgements and 49 checks a new transfer during termination. |
| [BundleTcpKeepaliveBoundary](../../../../../tests/protocol/dtn/BundleTcpKeepaliveBoundary.test) 0–2 | Peer activity around the idle deadline. |
| [BundleTcpReconnect](../../../../../tests/protocol/dtn/BundleTcpReconnect.test) 0–7 | Single attempt, configured retries, backoff and recovery. |
| [BundleTcpResidenceExpiry](../../../../../tests/protocol/dtn/BundleTcpResidenceExpiry.test) 0–7 | Storage expiry during a segmented transfer, old-session acknowledgements and fragment isolation. |

The [TCPCLv4 catalog](../../standard/rfc/rfc9174/catalog.md) groups the
following decisions by the behavior observed on the cleartext connection.
Runs refer to BundleTcpSession unless indicated otherwise.

| Decisions | Runs | Observation |
|---|---|---|
| TC4-033 | 27, 29 | Each peer role closes TCP after the configured 20 s wait for a missing contact header. |
| TC4-131, TC4-132 | 20, 19 | The same unknown session extension causes Contact Failure when critical and allows transfer when optional. |
| TC5-009 | 9 and BundleTcpKeepaliveBoundary 0–2 | After two seconds of silence the receiver terminates with Idle timeout. A keepalive one nanosecond early or processed first at equality resets the timer. A late keepalive cannot prevent termination. |
| TC5-015 | 18 | An acknowledgement for transfer 99 causes Message Unexpected, followed by a successful transfer. |
| TC5-022 | 10, 14, 44 | The trace correlates two or three distinct transfers with their respective acknowledgements. |
| TC5-043, TC5-049 | 0–2, 7–8, 10, 14, 44 | Compare each acknowledgement's flags, ID and cumulative byte count against the segment trace. Runs 1, 7 and 8 reach 19, 38, 57 and 59 bytes. In run 2 refusal prevents the last acknowledgement. |

The session tests exercise real TCP endpoints. Direct agent admission
in the three new probes bypasses TCP negotiation. Keep TLS, certificate
policy and arbitrary extension support separate from these results.

For additional BPv7 configurations, compare the IPN allocator encodings
in the [endpoint profile](../../protocol/bpv7/standards.md#ipn-endpoint-profile)
before widening address support. Review endpoint registration, fragment
retention and local resource policy separately at each relay. The
[security context checks](../../protocol/bpv7/bpsec-context-qualification.md)
verify published HMAC and AES-GCM examples. The protected CRC fixture
exercises a configured receiving agent. Neither establishes unrestricted
security policy interoperability or full agent coverage of every context.

## Execution record

Before the administrative change, ten fixtures passed 159 cases in
each of release and debug. The five TCPCLv4 fixtures above account for 71 cases per build.
BundleFormat, BundleDeliveryReport, BundleProtectedCrc,
[BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) and
[BundleStore_1](../../../../../tests/unit/BundleStore_1.test) supplied
the remaining baseline checks. None of those ten fixtures isolated
delivery of a valid envelope carrying an unsupported record. The added
registry probe exposed that gap on the same release library.

After the destination correction, the first eight fixtures in the
reproduction command passed 75 cases in each build. The registry fixture
at that point exercised only the destination. After the relay correction,
both builds passed the expanded registry fixture, BundleEncoding_1
and [BundleScheduledRouting](../../../../../tests/protocol/dtn/BundleScheduledRouting.test).
Those 47 cases per build include 17 expected configuration errors in
the scheduled routing fixture. The remaining 27 scheduled cases
exercise ordinary traffic.

A further paired replay after the relay correction passed all nine DTN
fixtures in the [campaign ledger](../../../audit/campaign/observations.csv)
in each mode, including the session and keepalive boundary cases.

The independent context verifier also passed its HMAC, two-target
integrity, primary and payload policy, and AES-GCM controls. The
verification scope is the selected research profile. The [applicability review](../../standard/inventory/applicability.csv)
identifies 348 conditional BPv7 and TCPCL decisions. Each needs evidence
for the selected role and configuration before widening the claim.

## Reproduction

The campaign used the working tree based on `d10b1064`, OMNeT++ 6.5.0
and INET 4.8.0. In the activated project environment, run the following
from the repository root with matching library modes.

```bash
for mode in release debug; do
    MODE="$mode" tests/run-test --jobs 2 \
        tests/protocol/dtn/{BundleAdministrativeRegistry,BundleCreationLifetime,BundleFlagAdmission}.test \
        tests/protocol/dtn/{BundleHopLimitReport,BundleDeliveryReport,BundleProtectedCrc,BundleReportDefaults}.test \
        tests/unit/BundleEncoding_1.test tests/protocol/dtn/BundleScheduledRouting.test
done
python3 -B doc/project/evidence/protocol/bpv7/verify_bpsec_contexts.py --aes
```
