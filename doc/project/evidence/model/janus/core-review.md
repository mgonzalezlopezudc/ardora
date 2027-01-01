# JANUS Band A version 4 Core assessment

**Core is supported for baseline coding and ordinary contention.** The
[paired replay](../../../audit/campaign/qualification-core-37531b93.csv)
covers the following mechanisms under ANEP-87 Edition A Version 2. Each
row has a passing observation in release and debug. The
[mandatory audit](mandatory-audit.md) identifies every mandatory trigger.
J2-025 requires a version 3 packet, J2-071 requires cargo and the 14
mandatory Annex D decisions require specific applications. Those triggers
fall outside the declared profile.

| Mechanism | Required behavior and boundary | Replay evidence |
|---|---|---|
| Baseline coding and timing | Encode a 64-bit frame, including CRC, to 32 preamble and 144 data chips. Verify their order and the 6.25 ms reference chip. | [Independent vectors](campaign.md#application-data-and-coding) vary all 34 application bits individually. [Radio observations](baseline-assessment.md) compare each transmitted bin, delivery and duration. J2-027 to J2-037, J2-045 to J2-050, J2-057 and J2-061. |
| Version 4 interval fields | Use Annexes B and C for reservation and repeat selectors, including transitions between exponent values. | [Interval comparison](../../../../../tests/unit/JanusIntervals_1.test) checks all 128 entries per table. J2-026, J2-110 and J2-115. |
| Acquisition and busy decision | Estimate power over the band for 352 chip durations before transmission. Evaluate busy after the estimate. | The adaptive tests below check 22 consecutive windows, both edges, a clear departure and initial deferral. J2-086, J2-087 and J2-092. |
| Contention | Back off on a busy attempt, recover when clear and abandon at the limit. | [Adaptive access](../../../../../tests/protocol/janus/JanusAdaptiveAccess.test) checks eventual transmission. Fixed background isolates the common counter, draw and slot logic below. J2-094 to J2-099 and J2-101 to J2-104. |

The result concerns the simulated symbol and MAC interfaces. It does
not establish full waveform interoperability, the random number distribution,
all optional services or the higher Edge and Dynamics levels.

## Band edges and adaptive tracking

The current access evidence includes discrete Band A frequency-edge checks
for J2-087. The earlier [campaign](campaign.md) left these edges open within
its selected observations. In the later fixtures, [JanusCarrierSenseBand](../../../../../tests/protocol/janus/JanusCarrierSenseBand.test)
compares 40 Hz probes just inside and outside both edges, and
[JanusCarrierSenseInterior](../../../../../tests/protocol/janus/JanusCarrierSenseInterior.test)
adds eight interior probes and an autonomous-sensing pair. The
[coverage ledger](coverage.md) records these fixtures, while the
[mandatory audit](mandatory-audit.md) still correctly leaves gaps between
probed frequencies. These discrete samples do not demonstrate continuous
coverage or physical modem performance.

For J2-086, J2-091 and J2-092, the production
[MAC](../../../../../src/ardora/linklayer/janus/JanusMac.cc) builds an adaptive
estimate from 22 windows and includes the final window before classifying it.
The [estimator](../../../../../src/ardora/linklayer/janus/JanusBackgroundEstimator.h)
uses a strict greater-than comparison against the estimate multiplied by
10<sup>0.3</sup>. The default fixed mode instead uses configured background power and
cannot demonstrate background estimation. The
[estimator unit fixture](../../../../../tests/unit/JanusBackgroundEstimation_1.test)
checks the exact comparison below, at and above the threshold. The
[fixed-mode access fixture](../../../../../tests/protocol/janus/JanusIdleAccess.test)
checks corresponding measured-power cases. The
[initial-order fixture](../../../../../tests/protocol/janus/JanusInitialEstimateOrder.test)
checks adaptive estimate and busy-signal order with a quiet final sample.
These observations do not by themselves establish the adaptive decision and
resulting departure near the threshold when the final sample changes the
estimate.

[JanusAdaptiveFinalWindow](../../../../../tests/protocol/janus/JanusAdaptiveFinalWindow.test)
exercises this boundary through the radio and MAC in two paired Band A runs.
The first 21 windows measure 1 pW. The entire final 100 ms window measures
2.0 pW in one run and 2.2 pW in the other. The independent means are 23/22
and 23.2/22 pW. Multiplication by 10<sup>0.3</sup> gives thresholds of approximately
2.086 and 2.104 pW. The first run reports idle and starts transmission at
2.2 s. The second reports busy and has no departure through 2.25 s. Both runs
check every initial power, the emitted estimate, callback order and the actual
radio departure. Both runs passed in release and debug with matched libraries.
The busy case establishes initial deferral only. Equality is covered at the
estimator interface. In the [original replay](../../../audit/campaign/qualification-janus-window.csv),
the unit fixture also checks the fraction of the remaining power gap
closed per update (J2-090). The idle steps close one quarter and the busy
steps one thirty-second. These weights are model choices. ANEP-87 A v2
§2.2.1 recommends faster tracking during silence.

Runs 2–7 hold the flat 40 Hz interferer at 2.4 pW. At each edge, 0,
10 and 20 Hz of overlap admit 0, 0.6 and 1.2 pW. Adding the 1 pW
background gives 1, 1.6 and 2.2 pW. Only the half-overlap case defers
transmission. A detector that admitted every overlapping source at
full power would also defer the quarter-overlap case.

Runs 8 and 9 start with the same busy last window. The next 100 ms
window contains 91 or 93 ms of the 1.2 pW pulse. The resulting 2.092
and 2.116 pW straddle the preceding 2.104 pW threshold. The MAC emits
the decision before updating the estimate. The observer checks the
updated power against the independently calculated idle or busy step
within 10⁻⁸ pW. This tolerance covers numerical integration in this
co-located simulation.

## Contention boundaries

The [slot comparison](../../../../../tests/protocol/janus/JanusContentionScaling.test)
moves one pulse across a slot boundary. Window 79 begins an eleven-window
slot, so another busy observation at 89 leaves the counter unchanged.
At 90 a new slot has begun. In runs 0 and 1 this pulse triggers the drop.
In runs 2 and 3 the pulse at 89 leaves the attempt alive until window 91.
The drop moves from 9.0 to 9.1 s in Band A and from 18.0 to 18.2 s in
Band B. No local transmission occurs. Band B is a timing control.

The [retry comparison](../../../../../tests/protocol/janus/JanusContentionRetryThreshold.test)
sets the first draw equal to each threshold and the next 0.001 below it.
The first packet therefore departs on the second eligible draw. The
second packet enters contention after a fresh busy observation. A draw
of 0.6 succeeds at 17.4 s for all seven previous counter values. Only
the initial probability of 2/3 permits that outcome. This tests the
effective reset when contention resumes. The exact internal write time
is outside the observation.
