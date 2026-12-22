# JANUS coverage

> **Kind:** ledger · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS checks](../../protocol/janus/checks.md), [Verification categories](categories.md)

All 17 fixtures passed in both modes. See the [verification record](results.md) for run counts, build identity and example traces. The table distinguishes the modeled logical packet from untested acoustic waveform and cargo behavior.

| Feature | Check | Evidence boundary |
| --- | --- | --- |
| JANUS-F-BASELINE | J4-BASELINE | Three independent wire vectors, corrupted data and CRC, unsupported versions and invalid lengths. |
| JANUS-F-TIMING | J4-TIMING | Partial Band A timing evidence. No waveform comparison. |
| JANUS-F-SCHEDULE | J4-SCHEDULE | All 256 entries and modeled occupancy, including the 720 s repeat. |
| JANUS-F-ACCESS | J4-SENSE, J4-ACCESS | Partial. Estimation, observation and contention branches have tests. Fixed background alone does not demonstrate estimation. |
| JANUS-F-SHARED-BAND | J4-ACCESS | Guard boundaries under the selected simulation policy. |
| JANUS-F-EMERGENCY | J4-EMERGENCY | Bypass and cancellation are selected policy evidence. |
| JANUS-F-WAKE | J4-WAKE | No on-air tone check. |
| JANUS-F-CARGO | J4-CARGO | No continuous hopping, separate coding or application vector check. |

## Assertion review

| Fixture | Runs per mode | Check | Verified behavior |
|---|---:|---|---|
| [JanusBaselineFormat_1](../../../../../tests/unit/JanusBaselineFormat_1.test) | 1 | J4-BASELINE | Class 1 wire bytes and CRC, damaged CRC preservation, field boundaries. |
| [JanusIntervals_1](../../../../../tests/unit/JanusIntervals_1.test) | 1 | J4-SCHEDULE | All version nibbles, both tables, exact tick overlap and overflow by one tick. |
| [JanusBackgroundEstimation_1](../../../../../tests/unit/JanusBackgroundEstimation_1.test) | 1 | J4-SENSE | Synthetic observation sequences and estimator reset. |
| [JanusContentionProbability_1](../../../../../tests/unit/JanusContentionProbability_1.test) | 1 | J4-ACCESS | Seven probabilities and an independent count limit of 8. |
| [JanusAcousticNoiseObservation_1](../../../../../tests/module/JanusAcousticNoiseObservation_1.test) | 2 | J4-SENSE | Integrated noise power in the listening band. |
| [JanusMacDestruction_1](../../../../../tests/module/JanusMacDestruction_1.test) | 1 | Lifecycle | Shutdown during ordinary observation and disposal of the pending packet. |
| [JanusNodeInvalidApplication_1](../../../../../tests/module/JanusNodeInvalidApplication_1.test) | 8 | J4-BASELINE | Expected configuration errors for invalid application inputs. |
| [JanusNode_1](../../../../../tests/module/JanusNode_1.test) | 1 | J4-TIMING | Emitted and delivered version, 100 ms propagation, 1.1 s duration and periodic departures. |
| [JanusBaselineFormat](../../../../../tests/protocol/janus/JanusBaselineFormat.test) | 1 | J4-BASELINE | Three literal wire vectors, packet filter, printer and sample interval selection. |
| [JanusIdleAccess](../../../../../tests/protocol/janus/JanusIdleAccess.test) | 52 | J4-VERSION, J4-ACCESS, J4-SCHEDULE, J4-EMERGENCY | CRC and data corruption, versions 3 and 15, short and long frames, overlapping reservations, repeat controls, guard, contention, energy and FIFO. |
| [JanusScheduledService](../../../../../tests/protocol/janus/JanusScheduledService.test) | 27 | J4-SCHEDULE, J4-EMERGENCY | Actual radio start, packet bytes, 22 windows, deadline, peer prediction, terminal outcomes, teardown and local rejection. |
| [JanusAdaptiveAccess](../../../../../tests/protocol/janus/JanusAdaptiveAccess.test) | 9 | J4-SENSE | Fixed and adaptive controls, interruption and reservation survival until release. |
| [JanusImportedChannel](../../../../../tests/protocol/janus/JanusImportedChannel.test) | 4 | J4-SENSE | Acoustic propagation and observation using imported inputs. |
| [JanusPerReception](../../../../../tests/protocol/janus/JanusPerReception.test) | 7 | J4-TIMING, J4-SCHEDULE | Synthetic packet loss prevents reservation installation. This short run cannot establish expiry. |
| [JanusWakeExchange](../../../../../tests/protocol/janus/JanusWakeExchange.test) | 9 | Private experiment | Emitted packet version and CRC, wake detection and delivery across three separate baselines. |
| [JanusInterruptedWake](../../../../../tests/protocol/janus/JanusInterruptedWake.test) | 3 | Private experiment | Interrupt each stage and complete a subsequent exchange after receiver recovery. |
| [MarineJanusGateway](../../../../../tests/protocol/maritime/MarineJanusGateway.test) | 6 | J4-VERSION, J4-BASELINE | Whole observation bytes, CRC and version rejection, subsequent valid input, event selection, timestamp precision and wired loss. |
