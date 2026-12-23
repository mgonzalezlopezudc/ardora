# Follow-up to the 377-fixture conformance review

**The first-frame AIS reservation check fails on both channels in both builds.**
Sixteen other findings now have passing checks in the selected scenarios.
The remaining finding requires licensed NMEA definitions.

The [original findings](../conformance-full/findings.csv) and
[coverage classifications](../conformance-full/requirements.csv) describe
the earlier snapshot. This follow-up checks those counterexamples using
test code, test output and the cited requirements. It leaves the original
classifications intact. Passing a named case establishes only the behavior
observed under its inputs.

## First-frame reservations

During startup, ITDMA (incremental time division multiple access) announces
the next slot on the same channel. ITU-R M.1371-6 Annex 2 §3.3.5.3 and
Table 20 specify a kept reservation and a final zero increment.
The [entry test](../../tests/protocol/ais/M13716AisClassAEntry.test)
matches transmitted reports to radio frames for MMSI 244001001. At the
selected ten-second reporting interval it observes three kept single-slot
Message 3 reports per channel before Message 1.

| Channel | Observed Message 3 slots | Advertised increments | Expected increments |
|---|---|---|---|
| A, 161.975 MHz | 2251, 3005, 3787 | 754, 754, 751 | 754, 782, 0 |
| B, 162.025 MHz | 2630, 3388, 4179 | 758, 754, 755 | 758, 791, 0 |

For example, the report at slot 3005 points to 3759. The next report
on A starts at 3787, 28 slots later than advertised. The last report
on each channel still announces another allocation. This observation
does not identify the cause or show how a receiving station reacts.

The ordinary fixture enforces identity, report type, count, keep state and
transition. It warns on the four increment differences. Run the separate
[strict comparison](../../tests/protocol/ais/check-first-frame) from the
repository root to make them fatal. Both invocations returned 1 for the
same differences with seed 0 over 180 seconds.

```sh
MODE=debug .agents/skills/ardora-simulation/scripts/with-ardora tests/protocol/ais/check-first-frame
MODE=release .agents/skills/ardora-simulation/scripts/with-ardora tests/protocol/ais/check-first-frame
```

## Results by finding

Each row refers to the [full review](../conformance-full/findings.csv).
The earlier 41-finding review used different identifiers.

| Finding | Result | What the comparison establishes |
|---|---|---|
| F01 | **Fails strict check** | A18 has four incorrect increments in the observed startup chain above. |
| F02 | Pass | Nine AIS fixtures retain assignment, cadence, channel access, packet integrity, retuning and release comparisons in optimized builds. The assignment test checks available reports before advancing its iterator. |
| F03 | Pass | [Replication](../../tests/protocol/dtn/BundleBlindReplication.test) and [contacts](../../tests/protocol/dtn/BundleContacts.test) keep destination and payload comparisons active in release. |
| F04 | Pass | Acoustic, multi-bearer and UDP gateway tests enforce the selected delivery, identity, payload and loss outcomes in both modes. |
| F05 | Pass | [Equipment](../../tests/protocol/vdes/EquipmentTestSupport.h) and ASM helpers retain the tested radio ordering, exclusion and recovery comparisons in release. |
| F06 | Pass | Six [AIS draws](../../tests/protocol/ais/ratdma-candidate-maintenance.md) bracket 25% and 50% and require matching peer reception. Twelve additional [ASM draws](../../tests/protocol/vdes/asm-broadcast-access.md) bracket 12.5% and 23.4375% with and without replacement. These are deterministic boundaries, not a distribution estimate. |
| F07 | Pass | [TCPCL](../../tests/protocol/dtn/BundleTcpSession.test) traces both session initializations and checks maximum receive units (MRUs). A 59-byte transfer splits into 19, 19, 19 and 2 bytes under a 19-byte segment limit. A 58-byte transfer limit prevents sending. Cases 7–9 check one second of outbound silence, disabled keepalives and the two-second idle timeout. |
| F08 | Pass with scope limit | Both [bulletin channels](../../tests/protocol/vdes/vde-ter-bulletin-board.md) carry Link ID 11. The medium rejects Link ID 17 data at 25 kHz on both. The encoder rejects both incompatible message and Link ID pairs. This exercises the transmit path with a scripted source. Receiver rejection of malformed over-the-air frames remains unverified. |
| F09 | Pass | [Satellite retries](../../tests/protocol/vdes/M20922VdeSatRetry.test) count all data fragments through 235 s. The uplink carries three fragments totaling 174 bytes. The downlink carries only its first 578-byte burst. The checks include session, ordinal, type and payload. |
| F10 | Pass | The [duplex probe](../../tests/protocol/vdes/VdeTerAutonomousTestSupport.h) matches the grant, lane and acknowledgment channel. A matching acknowledgment on the wrong leg precedes the valid one. Completion cannot precede the end of the valid transmission. |
| F11 | Pass | The original receiver was on the boundary. [Station 3](../../tests/protocol/vdes/AsmMotionProvider.test) now stays inside in both runs. Changing provider availability changes delivery from none to one exact payload. |
| F12 | Pass | Seven named controls now run automatically. OwnerFirst succeeds. SwappedTracks, WrongLine, DeferredDeparture, DeferredDelivery and InvalidProtocol require specific errors. InvalidLength requires suppression of the malformed packet. |
| F13 | Pass | [Seven invalid rows](../../tests/unit/AcousticChannelData_1.test) have updated hashes and separate diagnostic checks. A malformed digest tests syntax. A valid row edit with a stale hash was accepted, consistent with the [version 1 contract](../../doc/project/evidence/model/acoustic/channel-dataset-v1.md). Version 2 separately checks file identity. |
| F14 | Pass | Seven fixtures now reject non-finite numeric results in the reviewed comparisons. No naturally occurring non-finite output was observed. |
| F15 | Pass | [Mobile ranging](../../tests/unit/RuntimeMobileRangePosition_1.test) starts with a (4, −3, 2) m bias. Changing the ranges at fixed dead reckoning moves the recovered target. Moving an anchor and recomputing its range preserves that target to within 10⁻⁹ m. |
| F16 | **Unverified** | The [NMEA scope](../../doc/project/evidence/protocol/ais/standards.md) identifies 0183 v4.30. Licensed VDM and VDO definitions were unavailable. Sentence fields, fragment numbering, padding and checksum remain local evidence. |
| F17 | Pass with scope limit | [JANUS teardown](../../tests/module/JanusMacDestruction_1.test) observes one queue pull, no transmission and a pending MAC self-message. Both output streams must lack undisposed-object diagnostics. Cleanup is inferred from those diagnostics. |
| F18 | Pass | The [ASM queue](../../tests/protocol/vdes/AsmAccessTestSupport.h) requires 9, 7, 8 on air and successful callbacks with the corresponding request IDs in that order. |

## Verification

The [results](results.csv) list 101 affected native fixtures and one
additional version 2 dataset control. Each passed in debug and release
with zero skips. Each row represents one fixture selection per mode,
including all its ordinary runs and post-run controls. The 101 comprise
91 protocol, eight module and two unit fixtures. The remaining 275 of
the original 377 were outside this rerun. The strict AIS failure is
separate from these ordinary selections.

The TCPCL contact-refusal script passed cases 27–29 separately in each
mode. The two TLS scripts passed eight scenarios each per mode, 32 runs
in total. The encrypted control loads the delivery probe alone and
disables the plaintext session trace.

Five temporary release variants failed at the intended comparisons.
Moving the AIS equality draw just above threshold changed slot 4951 to
4952. Moving the ASM equality draw also changed its selected slot.
Expecting application 7 first failed the queue check. Expecting a 20-byte
MRU or two seconds of outbound silence failed the respective TCPCL checks.
The variants changed only test inputs or expectations.
