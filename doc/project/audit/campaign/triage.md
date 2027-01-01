# Mandatory decisions awaiting stronger evidence

The [Link 4 comparison](../../evidence/model/vdes/qualification.md#incomplete-puncturing-periods) covers the incomplete Table 5 pattern at the transmitter. The remaining work includes enabling new profiles, instrumenting internal stages and resolving source questions. The [partial](partial-checks.csv) and [conditional](mandatory-checks.csv) plans give the next check for each decision.

## Decisions without a campaign observation

The campaign register after the Core review contains 4,679 decisions. Of these, 908 are verified within scope and 94 are partial. The 3,677 below have no observation in this ledger. Other audits may have evidence. The 1,153 mapped and two review entries together account for 1,155 pending reviews.

| Force | Mapped | Review | Conditional | Outside | Informative | Unresolved | Total |
|---|---:|---:|---:|---:|---:|---:|---:|
| mandatory | 0 | 0 | 39 | 118 | 0 | 0 | 157 |
| recommended | 430 | 2 | 454 | 255 | 0 | 0 | 1141 |
| permitted | 70 | 0 | 126 | 37 | 0 | 0 | 233 |
| definition | 618 | 0 | 805 | 309 | 0 | 0 | 1732 |
| informative | 35 | 0 | 0 | 0 | 359 | 0 | 394 |
| unresolved | 0 | 0 | 0 | 0 | 0 | 20 | 20 |
| Total | 1153 | 2 | 1424 | 719 | 359 | 20 | 3677 |

## Next checks and dependencies

The 39 conditional mandatory decisions above and ten partial mandatory decisions below the verification threshold are listed once each. The 118 excluded mandatory decisions have their own revisit conditions in [exclusions.csv](exclusions.csv).

| Decisions | Assessment |
|---|---|
| V2E-021, V2E-030, V2E-031, V2E-033, V2E-034, V2E-039, V2E-046, V2E-049, V2E-050, V2E-109, V2M-006, V2M-012, V2M-021, V2M-025, V2M-029, V2M-034, V3L-008, V3L-139 | Require waveform or symbol observations. The bit interface ends before modulation and omits satellite VDE headers. Bit comparisons alone cannot establish RF envelope, spectrum, phase or transmitted symbol order. |
| V3L-025 | Provide selectable adjacent channels. The two fixed centres are 50 kHz apart and cannot distinguish a 25 kHz grid. |
| V4A-183, V4A-198 | The segment signing profile is absent. Bulletin verification concerns a separate message. |
| V4W-046, V4W-047 | Require negotiation between independent shore controllers. Preconfigured overlap does not exercise negotiation. |
| V4W-123 | Require a terrestrial simplified-terminal role. The current Message 90 capability field is fixed. |
| V5W-102, V5W-113, V5W-115 | Add an alternate uplink or random-access Link ID. Changes in logical channel preserve Link 21 for uplink data and 20 for random access. |
| BP5-017, BP5-018, BP5-047 | Add simultaneous local membership and forwarding eligibility. The current local and nonlocal branches are mutually exclusive. |
| BP5-098 | Add a producer cancellation operation on retained bundles, then compare pre-contact and post-release requests. |
| TC4-114, TC4-122, TC4-125 | The fixed-peer profile lacks the required optional negotiation policies. |
| TC4-127, TC4-129 | Require production session-extension transmission. |
| TC5-024 | The [session limit](../../evidence/model/dtn/core-review.md) permits at most 64 attempts from ID zero. A near-limit seed would change the profile. |
| TC5-065, TC5-103, TC5-104 | Provide a controllable local transport that can suspend a partial write. Splitting peer reads cannot interrupt the current whole-segment submission. |
| BP4-077, BP5-006 | Obtain deployment evidence for endpoint allocation or operator review of traffic and return capacity. |
| BP4-090, BP6-048 | Requires additional protected fragment or target profiles beyond the measured origination cases. |
| BP5-026 | Requires an independent production TCPCLv4 peer with correlated acceptance by the receiving bundle agent. |
| TC4-063, TC4-080 | Require a separate review of applicable trust and TLS policy. No security testing was performed. |
| I2C-073, V5S-004 | Seek authoritative interpretation of the candidate minimum or the distinction between final reception status and an actionable retry request. A replay cannot settle either ambiguity. |

## Evidence boundary

These groups describe test feasibility. The [VDES source review](../../evidence/model/vdes/source-review.md),
[qualification report](../../evidence/model/vdes/qualification.md),
[encoder](../../../../src/ardora/physicallayer/wireless/vdes/VdesTransmissionBits.cc)
and [reference vectors](../../../../tests/protocol/vdes/vdes_bits.py) identify
the observable stages. The [DTN profile review](../../evidence/model/dtn/profile-review.md)
and [mandatory decisions](../../evidence/model/dtn/mandatory.md) identify
the service and configuration boundaries for bundle processing.
