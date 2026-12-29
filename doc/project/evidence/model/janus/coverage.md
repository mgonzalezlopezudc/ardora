# JANUS coverage

> **Kind:** ledger · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS checks](../../protocol/janus/checks.md), [Verification categories](categories.md)

The [symbol coverage decision](../../../../../audit/conformance-current/janus.md) explains the split between J08a timing and J08b symbol values.

The original 17 fixtures passed in both modes. The additional wake-tone fixture passed in both modes too. See the [verification record](results.md) for run counts, build identity and example traces. The [expansion](../../../../../audit/conformance-current/expansion.md) records the additional comparisons for the optional chat profile.

| Feature | Check | Evidence boundary |
| --- | --- | --- |
| JANUS-F-BASELINE | J4-BASELINE, J4-VERSION | All sixteen baseline flag combinations, three independent wire vectors, corrupted data and CRC, unsupported versions and invalid lengths. |
| JANUS-F-TIMING | J4-TIMING | Band A preamble and data boundaries. Ordinary baselines carry logical bytes. |
| JANUS-F-SCHEDULE | J4-SCHEDULE | All 256 entries and modeled occupancy, including the 720 s repeat. |
| JANUS-F-ACCESS | J4-SENSE, J4-ACCESS | Partial. Estimation, observation and contention branches have tests. Fixed background alone does not demonstrate estimation. |
| JANUS-F-SHARED-BAND | J4-ACCESS | Guard boundaries under the selected simulation policy. |
| JANUS-F-EMERGENCY | J4-EMERGENCY | Bypass and cancellation are selected policy evidence. |
| JANUS-F-WAKE | J4-WAKE | Optional reservation prefix. Measure packet-level radio bursts, without claiming detection or waveform accuracy. |
| JANUS-F-CARGO | J4-CARGO | Opt-in 011-02 chat. Continuous hopping, separate coding, length and reservation limits, and recovered text. |
| JANUS-F-ENVIRONMENT | J4-ENVIRONMENT | Requests only. No response exchange or modulation claim. |

## Physical-layer exclusion F16

The [selected profile](../../protocol/janus/standards.md#physical-layer-profile-boundary) excludes requirements J03, J04 and J07 from waveform conformance. [`JanusPhyProfile.h`](../../../../../src/ardora/physicallayer/wireless/janus/JanusPhyProfile.h) supplies the chip counts. [`JanusTransmitter.cc`](../../../../../src/ardora/physicallayer/wireless/janus/JanusTransmitter.cc) validates a 64-bit version-4 baseline and creates a packet transmission spanning the calculated preamble and data durations. It does not construct an encoded or interleaved bit stream or a sequence of tone frequencies. The [threshold receiver](../../../../../src/ardora/physicallayer/wireless/janus/JanusReceiver.ned) uses minimum SNIR. The [PER transmitter](../../../../../src/ardora/physicallayer/wireless/janusper/JanusPerTransmitter.cc) carries the same packet and timing into a whole-signal reception model.

The retained evidence is the literal baseline and CRC vectors in `JanusBaselineFormat`, the 1.1 s duration and peer reception in `JanusNode_1`, and packet loss and reservation behavior in `JanusPerReception`. The [verification record](results.md) identifies the earlier build and passing runs. These observations establish selected logical and timing behavior and provide no comparison against ANEP-87 §§2.1.3, 2.1.4 and 2.1.6 waveform vectors. A waveform extension would need those comparisons before claiming compliance with the excluded requirements.

The [optional chat profile](../../../../../audit/conformance-current/janus.md#j09-and-the-optional-generic-text-chat-profile) carries tone indices through the radio and reconstructs the original bytes at the peer. Whole-packet reception still determines whether the decoder sees the signal.

## Assertion review

| Fixture | Runs per mode | Check | Verified behavior |
|---|---:|---|---|
| [JanusBaselineFormat_1](../../../../../tests/unit/JanusBaselineFormat_1.test) | 1 | J4-BASELINE | Class 1 wire bytes and CRC, damaged CRC preservation, field boundaries. |
| [JanusIntervals_1](../../../../../tests/unit/JanusIntervals_1.test) | 1 | J4-SCHEDULE | All version nibbles, both tables, exact tick overlap and overflow by one tick. |
| [JanusBackgroundEstimation_1](../../../../../tests/unit/JanusBackgroundEstimation_1.test) | 1 | J4-SENSE | Synthetic observation sequences and estimator reset. |
| [JanusContentionProbability_1](../../../../../tests/unit/JanusContentionProbability_1.test) | 1 | J4-ACCESS | Seven probabilities, one increment per busy slot and immediate abandonment at count 8. |
| [JanusAcousticNoiseObservation_1](../../../../../tests/module/JanusAcousticNoiseObservation_1.test) | 2 | J4-SENSE | Integrated noise power in the listening band. |
| [JanusMacDestruction_1](../../../../../tests/module/JanusMacDestruction_1.test) | 1 | Lifecycle | One queue pull and no transmission before explicit MAC deletion. Lifetime witnesses for the queued packet and pending timer must both expire during deletion. Both output streams must be free of undisposed-object diagnostics. |
| [JanusNodeInvalidApplication_1](../../../../../tests/module/JanusNodeInvalidApplication_1.test) | 8 | J4-BASELINE | Expected configuration errors for invalid application inputs. |
| [JanusNode_1](../../../../../tests/module/JanusNode_1.test) | 1 | J4-TIMING | Emitted and delivered version, 100 ms propagation, 1.1 s duration and periodic departures. |
| [JanusBaselineFormat](../../../../../tests/protocol/janus/JanusBaselineFormat.test) | 1 | J4-BASELINE | Three literal wire vectors, packet filter, printer and sample interval selection. |
| [JanusChatCoding_1](../../../../../tests/unit/JanusChatCoding_1.test) | 1 | J4-CARGO | Encoder example, length ranges, hop period, wrong pair, parity and truncation. |
| [JanusChatCargo](../../../../../tests/protocol/janus/JanusChatCargo.test) | 4 | J4-CARGO | Fixed 256-chip vector at 640 ms, unchanged cargo tones at 800 ms, rejection at 480 ms, disabled controls, peer bytes and time. |
| [JanusIdleAccess](../../../../../tests/protocol/janus/JanusIdleAccess.test) | 60 | J4-VERSION, J4-ACCESS, J4-SCHEDULE, J4-EMERGENCY | CRC and data corruption, versions 3 and 15, short and long frames, overlapping reservations, repeat controls, guard, contention, energy and FIFO. Runs 52–53 distinguish repeated energy within one slot from two busy slots and check reset after transmission. Runs 54–59 check elections at counts 4–7 and both edges of a busy slot. |
| [JanusScheduledService](../../../../../tests/protocol/janus/JanusScheduledService.test) | 27 | J4-SCHEDULE, J4-EMERGENCY | Actual radio start, packet bytes, 22 windows, deadline, peer prediction, terminal outcomes, teardown and local rejection. |
| [JanusAdaptiveAccess](../../../../../tests/protocol/janus/JanusAdaptiveAccess.test) | 10 | J4-SENSE | Fixed and adaptive controls, interruption and reservation survival until release. Run 9 interrupts sensing one nanosecond before completion. |
| [JanusImportedChannel](../../../../../tests/protocol/janus/JanusImportedChannel.test) | 4 | J4-SENSE | Acoustic propagation and observation using imported inputs. |
| [JanusPerReception](../../../../../tests/protocol/janus/JanusPerReception.test) | 7 | J4-TIMING, J4-SCHEDULE | Synthetic packet loss prevents reservation installation. This short run cannot establish expiry. |
| [JanusWakeTones](../../../../../tests/protocol/janus/JanusWakeTones.test) | 3 | J4-WAKE | Three four-chip tone bursts, Band A frequency order, preamble gap and contiguous 32-chip preamble and 144-chip data intervals. Disabled and ordinary controls. |
| [JanusWakeExchange](../../../../../tests/protocol/janus/JanusWakeExchange.test) | 9 | Private experiment | Emitted packet version and CRC, wake detection and delivery across three separate baselines. |
| [JanusInterruptedWake](../../../../../tests/protocol/janus/JanusInterruptedWake.test) | 3 | Private experiment | Interrupt each stage and complete a subsequent exchange after receiver recovery. |
| [MarineJanusGateway](../../../../../tests/protocol/maritime/MarineJanusGateway.test) | 6 | J4-VERSION, J4-BASELINE | Whole observation bytes, CRC and version rejection, subsequent valid input, event selection, timestamp precision and wired loss. |
| [JanusEnvironmentalRequest](../../../../../tests/protocol/janus/JanusEnvironmentalRequest.test) | 7 | J4-ENVIRONMENT | Runs 0–2 check transmitted bytes, timing and peer flags. Runs 3–4 distinguish unsupported AIS and WMO1 from the corrupted CRC in run 5. Run 6 varies PHY, sound velocity, time and channel while retaining BATHY. All runs check CRC-correct wrong version, schedule, class and type. |
