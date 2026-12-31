# JANUS coverage

> **Kind:** ledger · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS checks](../../protocol/janus/checks.md), [Verification categories](categories.md)

See the [conformance campaign](campaign.md) for the tested profiles, results and remaining limits.

The [symbol coverage decision](../../../../../audit/conformance-current/janus.md) explains the split between J08a timing and J08b symbol values.

The original 17 fixtures passed in both modes. The additional wake-tone fixture passed in both modes too. See the [verification record](results.md) for run counts, build identity and example traces. The [expansion](../../../../../audit/conformance-current/expansion.md) records the additional comparisons for the optional chat profile.

| Feature | Check | Evidence boundary |
| --- | --- | --- |
| JANUS-F-BASELINE | J4-BASELINE, J4-VERSION | All sixteen baseline flag combinations, three independent wire vectors, corrupted data and CRC, unsupported versions and invalid lengths. |
| JANUS-F-TIMING | J4-TIMING | Table III bands A–E, reference and doubled chip duration, logical bytes and physical symbol order. |
| JANUS-F-SCHEDULE | J4-SCHEDULE | All 256 entries and modeled occupancy, including the 720 s repeat. |
| JANUS-F-ACCESS | J4-SENSE, J4-ACCESS | Partial. Estimation, observation and contention branches have tests. Fixed background alone does not demonstrate estimation. |
| JANUS-F-SHARED-BAND | J4-ACCESS | Guard boundaries under the selected simulation policy. |
| JANUS-F-EMERGENCY | J4-EMERGENCY | Bypass and cancellation are selected policy evidence. |
| JANUS-F-WAKE | J4-WAKE | Optional reservation prefix and power-gated decoder startup. |
| JANUS-F-CARGO | J4-CARGO | Opt-in 011-02 chat. Continuous hopping, separate coding, length and reservation limits, and recovered text. |
| JANUS-F-ENVIRONMENT | J4-ENVIRONMENT | Standard request flags and optional private observation replies over chat. |
| JANUS-F-APPLICATIONS | J4-ANNEXD | All 25 layouts, selected fixed vectors and single-peer exchanges. |
| JANUS-F-LEGACY | J4-LEGACY | Optional version 3 baseline and reservation timing. |

## Physical-layer exclusion F16

F16 delimits the earlier packet-level audit. The [current profile](../../protocol/janus/standards.md#physical-layer-profile-boundary) adds an ordered symbol model to each ordinary baseline. The [chip fixture](../../../../../tests/protocol/janus/JanusChipReception.test) compares the 176 slots for a literal eight-byte packet against a fixed vector. Its collision controls distinguish a preamble hit from interference in an adjacent slot and a correctable data erasure. These observations extend the evidence for J03, J04, J07 and J08b at symbol level. The audit counts describe the earlier build.

The [receiver](../../../../../src/ardora/physicallayer/wireless/janus/JanusReceiver.cc) uses rectangular frequency slots and hard erasures when enabled. The [cargo fixture](../../../../../tests/protocol/janus/JanusCargoLoss.test) contrasts a valid header followed by lost cargo with a damaged header. A reservation begins at the baseline boundary, although the MAC learns about it at whole-frame delivery. Waveform acquisition, Doppler tracking and modem interoperability remain outside this evidence.

## Assertion review

| Fixture | Runs per mode | Check | Verified behavior |
|---|---:|---|---|
| [JanusBaselineFormat_1](../../../../../tests/unit/JanusBaselineFormat_1.test) | 1 | J4-BASELINE | Class 1 wire bytes and CRC, damaged CRC preservation, field boundaries. |
| [JanusContentionScaling](../../../../../tests/protocol/janus/JanusContentionScaling.test) | 2 | J4-ACCESS | Check every observation through congestion at 9 s in Band A and 18 s in Band B. |
| [JanusApplicationBits_1](../../../../../tests/unit/JanusApplicationBits_1.test) | 1 | J4-BASELINE, J4-TIMING | Compare 35 inputs with independent byte and tone sequences. Check strict decoding and correction with altered flush bits. |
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
| [JanusScheduledService](../../../../../tests/protocol/janus/JanusScheduledService.test) | 30 | J4-SCHEDULE, J4-EMERGENCY | Actual radio start, packet bytes, 22 windows, deadline, peer prediction, terminal outcomes, teardown and local rejection. |
| [JanusAdaptiveAccess](../../../../../tests/protocol/janus/JanusAdaptiveAccess.test) | 10 | J4-SENSE | Fixed and adaptive controls, interruption and reservation survival until release. Run 9 interrupts sensing one nanosecond before completion. |
| [JanusImportedChannel](../../../../../tests/protocol/janus/JanusImportedChannel.test) | 4 | J4-SENSE | Acoustic propagation and observation using imported inputs. |
| [JanusPerReception](../../../../../tests/protocol/janus/JanusPerReception.test) | 7 | J4-TIMING, J4-SCHEDULE | Synthetic packet loss prevents reservation installation. This short run cannot establish expiry. |
| [JanusWakeTones](../../../../../tests/protocol/janus/JanusWakeTones.test) | 3 | J4-WAKE, J4-TIMING | Three four-chip tone bursts, Band A frequency order, preamble gap and contiguous 32-chip preamble and 144-chip data intervals. Disabled and ordinary controls. |
| [JanusWakeExchange](../../../../../tests/protocol/janus/JanusWakeExchange.test) | 9 | Private experiment | Emitted packet version and CRC, wake detection and delivery across three separate baselines. |
| [JanusInterruptedWake](../../../../../tests/protocol/janus/JanusInterruptedWake.test) | 3 | Private experiment | Interrupt each stage and complete a subsequent exchange after receiver recovery. |
| [MarineJanusGateway](../../../../../tests/protocol/maritime/MarineJanusGateway.test) | 6 | J4-VERSION, J4-BASELINE | Whole observation bytes, CRC and version rejection, subsequent valid input, event selection, timestamp precision and wired loss. |
| [JanusEnvironmentalRequest](../../../../../tests/protocol/janus/JanusEnvironmentalRequest.test) | 7 | J4-ENVIRONMENT | Runs 0–2 check transmitted bytes, timing and peer flags. Runs 3–4 distinguish unsupported AIS and WMO1 from the corrupted CRC in run 5. Run 6 varies PHY, sound velocity, time and channel while retaining BATHY. All runs check CRC-correct wrong version, schedule, class and type. |
| [JanusViterbi_1](../../../../../tests/unit/JanusViterbi_1.test) | 1 | J4-BASELINE, J4-CARGO | Hard errors, erasures, ambiguous paths, wrong hopping pair, missing preamble chip and truncation. |
| [JanusRepeatApplication_1](../../../../../tests/module/JanusRepeatApplication_1.test) | 1 | J4-SCHEDULE | The application queues a three-frame chain with index 3. The last frame clears its repeat flag. |
| [JanusChipReception](../../../../../tests/protocol/janus/JanusChipReception.test) | 13 | J4-TIMING, J4-BASELINE | Table III band and timing, fixed 176-slot vector, pulse placement, doubled duration, incompatible chip rate and competing JANUS arrivals offset by zero, one or two chips. |
| [JanusCargoLoss](../../../../../tests/protocol/janus/JanusCargoLoss.test) | 4 | J4-CARGO, J4-SCHEDULE | Cargo CRC, baseline CRC, collision over the entire cargo and clean control. Only the invalid baseline loses the reservation. Verify every 100 ms decision from 4.2 through 9.1 s on the reserved paths, reply identity and clean text. |
| [JanusPhysicalWake](../../../../../tests/protocol/janus/JanusPhysicalWake.test) | 5 | J4-WAKE | Complete precursor, weak tones, absent precursor, missed detection and excessive startup delay. Verify readiness, a lone tone, reversed suffix, 1 ns interruption and later recovery. |
| [JanusApplicationChatEnvironment](../../../../../tests/protocol/janus/JanusApplicationChatEnvironment.test) | 4 | J4-CARGO, J4-ENVIRONMENT | Addressed text and three request selections with private measurement replies at twice the normal chip duration. |
| [JanusQualifiedPer](../../../../../tests/protocol/janus/JanusQualifiedPer.test) | 1 | Private experiment | Synthetic profile import with separate sensitivity, digest and support-bound rejection controls. |
| [JanusExternalCodec_1](../../../../../tests/unit/JanusExternalCodec_1.test) | 1 | J4-BASELINE, J4-CARGO | Six complete frozen codewords, including 480-byte cargo, strict and correcting reception, and a substitution beyond the old prefix. |
| [JanusReliableChat](../../../../../tests/protocol/janus/JanusReliableChat.test) | 6 | Private experiment | Direct and relayed routes, lost acknowledgment, duplicate suppression, wrong ID, deadline equality and a one-tick timeout. Invalid relay checked separately. |
| [JanusAnnexD_1](../../../../../tests/unit/JanusAnnexD_1.test) | 1 | J4-ANNEXD, J4-SCHEDULE | Application bytes, coding and padding, malformed frames, AIS conversions and field limits. Eleven version 3 selectors use legacy intervals when enabled and are rejected when disabled. Includes reservation and repeat examples through one year. |
| [JanusAnnexExchange](../../../../../tests/protocol/janus/JanusAnnexExchange.test) | 13 | J4-ANNEXD | Native exchanges over the chip receiver, including address replacement, linked replies and transmit-only operation. |
| [JanusLegacyAccess](../../../../../tests/protocol/janus/JanusLegacyAccess.test) | 4 | J4-LEGACY | Disabled and enabled version 3, corrupt baseline and version 4 emission control. |
| [JanusMandatoryCargo_1](../../../../../tests/unit/JanusMandatoryCargo_1.test) | 1 | J4-ANNEXD, J4-CARGO | Emergency cargo reservation boundaries and chat reply coding. Read the schedule flag, mode and index directly from ten encoded baselines. Compare capacity including encoder flush and reject the preceding shorter interval. |
| [JanusChatReplyStatus](../../../../../tests/protocol/janus/JanusChatReplyStatus.test) | 6 | J4-ANNEXD | Both chat layouts deliver a matching negative reply as status zero and a positive reply as one. A received negative reply for another ID leaves the request unsettled. |
| [JanusCarrierSenseBand](../../../../../tests/protocol/janus/JanusCarrierSenseBand.test) | 4 | J4-SENSE | Band A adaptive access measures 22 consecutive 16-chip windows. Four 40 Hz probes distinguish just-inside blockers at both band edges from just-outside controls that depart after exactly 352 chips. |
