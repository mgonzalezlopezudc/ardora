# ARDORA black-box conformance follow-up

This historical snapshot precedes the [375-fixture review](../conformance-b275f0be/README.md), which supersedes the failure and scope decisions below.

All **371 native fixtures passed in debug and release** with their regular
selections. That gives 742 fixture and build combinations. Repeated runs
of a fixture count once per mode. Eight supplementary TLS controls also
passed in each build.

**Three separate TCPCL checks fail in both builds.** A missing contact header produces
a TCP reset at either endpoint. Sending two segments before the first
refusal arrives produces one refusal. The [observations and commands](../../plan/pending/conformance-remediation.md#tcpcl-contact-refusal-and-satellite-recovery)
are separate from the regular fixture selections.

The [requirement review](../../plan/pending/conformance-partial-review.md)
now identifies release checks for all 135 requirements classified as
partially covered in the original debug audit. It also lists the scenarios
that those checks can still miss. The [remediation report](../../plan/pending/conformance-remediation.md)
tracks 36 addressed findings and five open findings. F14 and F17 need
addressed or interrogation services. The decoder rejected all 14 candidate
inputs in both builds while the Message 16 and 18 controls passed. F16,
F19 and F20 need observations of waveform processing or individual signal
detections beyond the available packet-level evidence.

## What was checked

The [native results](native-results.csv) count one fixture path per mode,
using the embedded run selection. A passing result means the test runner
accepted that selection. It can include expected errors. It cannot establish
that every comparison ran, or that a requirement is fully covered.
The separate TCPCL probes are excluded from these totals.

The working tree was based on `d47644ed6c4de569ee37193ace442a0e136575d9`
with local changes and untracked tests. The CSV records each fixture's
SHA-256 and links it by ID to the [original file review](../conformance-6882c219/tests.csv).
Of 371 fixtures, 275 have identical bodies, 87 have modified bodies
and nine are new. Even an unchanged body can use a changed helper.
The [supporting file hashes](inputs.sha256) include test headers,
NED files, configuration, scripts and the runner. F41 removed the two
redundant ModeCapacity and ModeSignaling fixtures.

The [original audit](../conformance-6882c219/README.md) reviewed 364 files
and 39 supplementary cases. This follow-up checked the new fixtures,
changed comparisons and remaining gaps. It preserves the original
assertion-group scores. It does not claim a fresh independent review of
every historical group. No ARDORA implementation was read for this pass.

## Nine new fixtures

Independent reviewers checked the nine additions using the fixtures,
test helpers and primary standards. The verdicts below apply to the
specific claims in both debug and release. A direct, effective comparison
can cover just one part of a broader rule.

| Fixture and runs | Requirement and evidence | What could still pass |
|---|---|---|
| [Class B SO assignment](../../tests/protocol/ais/M13716AisClassBSoAssignment.test#L15) · 0 | A28, M.1371-6 A2-3.3.6 and Table 65. Effective for the assigned flag and cadence through the chosen turn and speed change. | An incorrect expiry between two observed reports. |
| [Entry selection](../../tests/protocol/ais/M13716AisEntrySelection.test#L54) · 0–1 | A17, A2-3.3.5.2.1–2. Effective for choosing both observed edges and matching the first radio transmission. | A misplaced interval or a fixed nominal start. Both runs observed slots 2251–2288. |
| [Report defaults](../../tests/protocol/dtn/BundleReportDefaults.test#L82) · 0–1 | B21, RFC 9171 §5.1. Effective for default suppression under four requests. Enabled reception, delivery and deletion have positive controls. | No UDP forwarding report in either policy. The TCPCL fixture supplies the positive control for a different transport. |
| [TCPCL active opens](../../tests/protocol/dtn/BundleTcpReconnect.test#L42) · 0–3 | B21 and T13. Effective for report ordering after the single transfer ACK, silence on refusal and one observed open on a closed port. | Retry timing is inconclusive. RFC 9174 §4.1 allows stopping after failure. The selected profile made no second attempt by 125 s. |
| [Terrestrial channels](../../tests/protocol/vdes/VdeTerBulletinTestSupport.h#L260) · 0–1 | V29, M.2092-2 A4-4.13. Effective for separate acquisition on 1024 and 2024 followed by an access transmission. | Failure to monitor both channels concurrently. |
| [Terrestrial continuation](../../tests/protocol/vdes/VdeTerSessionTestSupport.h#L222) · 0–5 | V33, A4-4.17. Effective for the 14-fragment boundary, renewal, ship response to scripted denial and later service to a competitor. | The shore might never choose EDN 3. In the contention run the incumbent could renew. |
| [Downlink history](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h#L1325) · 0–6 | V48, A5-3.11 and Table 80. Effective for the three mask positions, the retried fragments and the selected retry limits. | A mix-up between two concurrent data channels. Seven unused bits set to one are a profile expectation. |
| [Downlink stopping time](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h#L359) · 0–4 | V49, A5-3.11. Effective for stopping at two or three consecutive lost replies and resetting after a received reply. | A stale grant spanning the deadline. The fixture renews per subframe. |
| [Uplink history](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h#L1450) · 0–4 | V50, A5-3.12 and Table 82. Effective for per-session mask shifts, retries and different allocated capacities. The exact idle-bit pattern is profile-specific. | A mask that fails to reset after a Link ID change. Both ships retain Link ID 21. [V51](../../plan/pending/conformance-remediation.md#uplink-recovery-after-200-allocated-bursts) separately checks lost replies. |

## Reproduce the native selections

From the checkout root with matching INET and ARDORA libraries, run each
file in isolation. The two build modes use the same path list.

```bash
sha256sum --check --quiet audit/conformance-follow-up/inputs.sha256 || exit 1
for mode in debug release; do
    while IFS=, read -r fixture baseline state digest debug release; do
        printf '%s  %s\n' "$digest" "$fixture" | sha256sum --check --quiet || exit 1
        MODE=$mode .agents/skills/ardora-simulation/scripts/with-ardora tests/run-test "$fixture" || exit 1
    done < <(tail -n +2 audit/conformance-follow-up/native-results.csv)
done
```

The [eight native TLS controls](../../doc/project/evidence/model/dtn/tcpclv4-qualification.md#native-mutually-authenticated-tls)
passed in both modes through the standalone launcher. The controls check
delivery, rejection and handshake counters. They leave the exact policy
failure message and the handshake order on the wire unresolved.
