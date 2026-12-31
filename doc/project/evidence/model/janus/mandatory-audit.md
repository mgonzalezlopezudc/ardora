# Mandatory JANUS requirements

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS standards](../../protocol/janus/standards.md), [Coverage](coverage.md)

**Use adaptive background estimation for studies of ordinary channel access.**
A fixed estimate lets a scenario supply the noise floor, but cannot demonstrate
that the node estimates it. The additional tests exercise callback order, interior frequencies,
retry thresholds and every supported eight-bit plaintext chat length.
The [sample-level report](../../../../../audit/janus/qualification.md) covers a separate offline receiver.

This review covers the working tree based on `befe545b`, including the new
JANUS fixtures. The unit of review is one statement marked mandatory in the
[baseline catalog](../../standard/nato/anep-87-a-v2/requirements/janus-baseline.csv)
or [application catalog](../../standard/nato/anep-87-a-v2/requirements/janus-applications.csv).
Of 271 statements, 9 baseline and 14 application statements have that force.
The tables below account for all 23. The review checks the explicit obligations
in ANEP-87 Edition A Version 2 against the catalog, using physical PDF pages.
It excludes publication handling, optional capabilities, recommendations and
field definitions as separate counting units. It does not certify a modem.

## Baseline and access

| ID | Trigger and implementation | Executable evidence and limit |
| --- | --- | --- |
| J2-025 | Version 3 schedule, Table I and Annex E, pp. 17 and 107. The interval decoder uses the legacy anchors. | I3 checks all selectors. L checks the v3 reservation over the radio. Legacy chat itself is a local extension. |
| J2-026 | Version 4 or higher, Table I, p. 17. The supported v4 profile uses Annexes B and C. | I4 checks both tables. Later packet versions are rejected and carry no support claim. |
| J2-071 | Cargo, §2.1.10, p. 24. The encoder sets the schedule bit and selects a reservation covering the coded cargo and flush. | R checks all ten supported cargo layouts at selected sizes. S sweeps every eight-bit plaintext chat length. Other coding widths and non-chat layouts retain selected examples. |
| J2-086 | Ordinary transmission, §2.2.1, p. 26. The adaptive MAC initializes the in-band estimate from channel measurements. | A measures the estimate under synthetic changes. The default fixed profile supplies a value externally. |
| J2-087 | Immediately before transmission, §2.2.1, p. 26. The MAC collects 22 windows of 16 chip durations. | B measures the first departure and probes both Band A edges. F adds eight interior frequencies. Gaps between probes could still escape detection. |
| J2-092 | Ordinary attempt, §2.2.1, p. 27. The MAC updates the initial estimate before deciding busy. | A checks values and departure times. O checks callback order on the same tick. The instant of internal computation remains unobserved. |
| J2-094 | Busy attempt, §§2.2.1–2, pp. 27–28. The MAC waits for idle and enters contention before retry. | C covers persistent contention through abandonment. A covers eventual departure. T verifies retry thresholds with controlled draws. Random number distribution remains untested. |
| J2-110 | Version 4 reservation, Annex B, p. 35. Split the seven-bit selector into three exponent bits and four mantissa bits. | I4 checks all 128 reservation durations against a separate table. |
| J2-115 | Version 4 repetition, Annex C, p. 39. Split it into two exponent bits and five mantissa bits. | I4 checks all 128 repeat durations using seconds, including the disputed day conversion at index 10. |

The [interval decoder](../../../../../src/ardora/linklayer/janus/JanusIntervals.cc)
selects the table by version. The [MAC](../../../../../src/ardora/linklayer/janus/JanusMac.cc)
implements the measurement and backoff sequence in `completeObservation`. The [Annex D encoder](../../../../../src/ardora/linklayer/janus/JanusAnnexD.cc)
computes capacity in encoded octet times. The
[application service](../../../../../src/ardora/applications/janus/JanusAnnexService.cc)
matches acknowledgments by type, endpoints and message ID.

## Application obligations

R checks the transmitted header fields at the encoder boundary. Each row gives
the payload size including cargo CRC, followed by the required reservation
index at a 1.1 s baseline. Every immediately shorter index must fail.
For example, ten octets plus the encoder flush take 1.1 s. Index 5 gives
1.12 s, while index 4 gives 0.96 s. These counts apply to the stated
messages and rate. They do not determine the size of arbitrary application data.

| ID | Annex D trigger and PDF page | Evidence |
| --- | --- | --- |
| JD-003 | 000-01 position, 42 | R39, 14 octets, index 8 |
| JD-012 | 000-02 status, 45 | R40, 10 octets, index 5 |
| JD-022 | 000-03 combined, 48 | R41, 20 octets, index 12 |
| JD-028 | 000-04 when and where, 52 | R42, 12 octets, index 7 |
| JD-033 | 000-05 how, 55 | R43, 11 octets, index 6 |
| JD-055 | 002-08 with one contact, 64 | R45, 15 octets, index 8 |
| JD-080 | 011-01 SMS, 75–76 | R47, 5 octets, index 2. Bit 6 is set and bit 23 is clear. |
| JD-085 | 011-02 generic chat, 78 | R48, 4 octets, index 2 |
| JD-090 | 011-03 acknowledged chat, 81 | R49, 5 octets, index 2 |
| JD-096 | 011-03 valid ACK, 83 | P and Q, clear coding bit |
| JD-097 | 011-03 negative reply, 83 | Q, set coding bit reports failure for the matching ID |
| JD-100 | 011-04 compressed chat, 85 | R50, 6 octets, index 3 |
| JD-103 | 011-04 valid ACK, 87 | P and Q, clear coding indicator |
| JD-104 | 011-04 negative reply, 87 | Q, set coding indicator reports failure for the matching ID |

## Assertion trace

Each group below uses an unconditional exception or the
[release-safe JANUS check](../../../../../tests/protocol/janus/JanusCheck.h).
The comparisons apply in debug and release builds. The evidence is effective
for the individual observations listed. The broader limits in the tables
apply in both modes. I3 and L complement one another, as do A, B and C
for access, and P and Q for replies. I4 and R provide the direct selector
and cargo-boundary comparisons respectively.

* **I3 and I4.** [AnnexBoundaries](../../../../../tests/unit/JanusAnnexBoundaries_1.test),
  lines 15–35, compares v3 durations to powers calculated from the last
  anchor and rejects legacy schedules with the option disabled.
  [Intervals](../../../../../tests/unit/JanusIntervals_1.test), lines 15–51,
  compares v4 selectors to reference tables. **L** uses [LegacyOnAir](../../../../../tests/protocol/janus/JanusLegacyOnAir.test),
  runs 0–5, lines 23–84, to observe radio starts, CRC rejection, selector
  53, delivery and disabled controls.
* **A.** [AdaptiveAccess](../../../../../tests/protocol/janus/JanusAdaptiveAccess.test),
  runs 0–9, lines 148–204, compares synthetic power changes, estimates,
  busy decisions and departures. **B** uses [CarrierSenseBand](../../../../../tests/protocol/janus/JanusCarrierSenseBand.test),
  runs 0–3, lines 38–71, to distinguish 40 Hz probes inside and outside
  the two band edges. **C** uses [ContentionScaling](../../../../../tests/protocol/janus/JanusContentionScaling.test),
  runs 0–1, lines 35–60, to require all 90 decisions, one congestion drop
  and no departure in each band.
* **R and P.** [MandatoryCargo](../../../../../tests/unit/JanusMandatoryCargo_1.test),
  lines 17–50 and 52–63, checks header bytes, insufficient-reservation
  exceptions and both ACK encodings. **Q** uses [ChatReplyStatus](../../../../../tests/protocol/janus/JanusChatReplyStatus.test),
  runs 0–5, lines 29–55, to observe reply bytes and application results.
  A negative reply for another ID must arrive without settling the request.

* **O and F.** [InitialEstimateOrder](../../../../../tests/protocol/janus/JanusInitialEstimateOrder.test),
  lines 38–61, checks the changed estimate before the busy callback at 2.2 s.
  [CarrierSenseInterior](../../../../../tests/protocol/janus/JanusCarrierSenseInterior.test),
  runs 0–7, lines 38–71 and 116, checks power, busy status and deferral.
* **T.** [ContentionRetryThreshold](../../../../../tests/protocol/janus/JanusContentionRetryThreshold.test),
  runs 0–6, lines 19–77, rejects a draw equal to each threshold and accepts
  one 0.001 below it. The fixture checks the draw count and departure time.
* **S.** [CargoPaddingSweep](../../../../../tests/unit/JanusCargoPaddingSweep_1.test),
  lines 13–56, enumerates 1,431 lengths across 011-02 through 011-04,
  checks the first sufficient reservation and rejects the preceding selector
  where one exists. Decoding must recover the entire plaintext.
