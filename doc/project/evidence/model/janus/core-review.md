# JANUS access evidence for Core preparation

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
estimator interface. In the same [paired replay](../../../audit/campaign/qualification-janus-window.csv),
the unit fixture also checks the fraction of the remaining power gap
closed per update (J2-090). The idle steps close one quarter and the busy
steps one thirty-second. These weights are model choices. ANEP-87 A v2
§2.2.1 recommends faster tracking during silence.

A separate post-acquisition pair just below and above the measured adaptive
threshold would exercise subsequent tracking without relying on equality in a
floating-point radio calculation. This is a proposed check.

For J2-087, retain the existing inside/outside edge pairs and add a partially
overlapping 40 Hz source at each edge, paired with a fully outside source of
the same power. Compare independently integrated in-band power as well as
busy and departure signals. Control its power so the partial overlap crosses
the adaptive threshold. This tests overlap weighting at each band edge. Execute the proposed cases in both matching
build modes before using them to reassess Core readiness.
