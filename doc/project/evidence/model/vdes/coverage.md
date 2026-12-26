# VDES research profile and evidence

> **Kind:** ledger · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [VDES standards family](../../protocol/vdes/standards.md), [VDES implementation plan](../../../../../plan/done/vdes.md)

The implementation starts at AIS commit `2705edf7e4f538768eee063ea39a81a6db77aa12`. The branch uses the approved plan's research scope. C1 records the physical and protocol contracts for the first release. Evidence for later releases is added with the relevant implementations.

| Area | Scope and evidence |
| --- | --- |
| ASM PHY | Packet-level capacity, CRC, exact burst duration, and configurable threshold reception. Waveform coding, interleaving, scrambling and calibrated error rates are outside the profile. |
| ASM access | Two 16 kHz channels, autonomous RATDMA, announced MITDMA chains and shore-managed fixed resources. Designated mobile schedules are local scenario inputs. |
| TER control and access | Bulletin discovery, controlled simplex and duplex signaling, and autonomous upper-leg operation. Tests cover assignment validity, short-data reply windows and fixed-band receive switching. |
| TER data delivery | Allocated unsigned segments, selective acknowledgment, controlled broadcasts and relay, and functional Link ID 17/19 switching. [Terrestrial verification](r2-verification.md) records the release evidence. |
| Co-located equipment | AIS, ASM and TER use local RF admission. Already active RF completes even when a higher-priority commitment arises late. Track such conflicts and missed opportunities in experiments. |
| AIS regression | All 57 protocol tests passed against a fresh debug library at the pinned AIS base on the checkout's OMNeT++ 6.5.0 toolchain. |

The [standards catalog](../../standard/itu-r-m2092-2/catalog.md) defines the clauses and initial wire limits. The plan lists the reachability conditions, independent fixtures and tests for each implementation step.

## Physical-layer exclusions F19 and F20

The [VDES profile boundary](../../protocol/vdes/standards.md#physical-layer-profile-boundary) excludes ASM bit-level processing (V01) and overlapping satellite bulletin waveform detection (V64). [`VdesPhyMode.cc`](../../../../../src/ardora/physicallayer/wireless/vdes/VdesPhyMode.cc) defines information capacity, bandwidth, symbol rate and symbol count for the selected Link IDs. [`VdesTransmitter.cc`](../../../../../src/ardora/physicallayer/wireless/vdes/VdesTransmitter.cc) validates the packet length and bandwidth and passes a logical packet, calculated duration and analog signal representation to the radio medium. [`VdesReceiver.cc`](../../../../../src/ardora/physicallayer/wireless/vdes/VdesReceiver.cc) uses packet-level decisions with a configurable mean SNIR threshold and a separate Link ID 19 quality check. Neither the ASM receiver nor the satellite receiver uses bit-level demodulation or spreading-code correlations to determine receptions.

| Finding | Retained acceptance evidence | Observation needed for a waveform extension |
| --- | --- | --- |
| F19 | [ASM PHY fixture evidence](../../../../../tests/protocol/vdes/asm-phy.md) compares logical information lengths, Link IDs 1, 2, 3, 6 and 7, RF airtime, adjacent slots across a minute boundary, delivered packets and CRC and error controls. | Independent comparison of the actual coded, interleaved and scrambled bit streams under M.2092-2 A3-3.7 and Annex 2, including scrambling in the absence of FEC. |
| F20 | [Satellite overlap fixture](../../../../../tests/protocol/vdes/vde-sat-phy.md#overlapping-bulletin-starts) checks decoded bulletin identities and reception end times at one simulation tick, 50 ms and 500 ms offsets, including equal power and a 30 dB relative-power difference. A later clear bulletin must decode in every run. | Separate detection of overlapping downlink waveforms under A5-2.5.2 and A6-5, with controlled code, relative timing and power for the selected modulation and coding scheme. Packet decoding and resource selection follow detection. |

These are explicit profile exclusions, with the original waveform requirements retained for future work. Fixture evidence describes logical packets and RF occupancy. It does not demonstrate bit-level coding or multi-signal detection. The overlapping-bulletin runs do not establish an ability to detect multiple simultaneous signals using the standardized spreading codes.

## AIS baseline

The checkout had the local `AGENTS.md` edit and the reviewed plan. The baseline build excluded the untracked VDES sources while the protocol tests used the unchanged AIS source and expected results. At the repository root, source the checkout's OMNeT++ 6.5.0 and INET environments, then run:

```sh
make MODE=debug CONFIGNAME=debug-vdes65 \
  EXTRA_MAKEMAKE_OPTIONS='-Xinet/linklayer/vdes -Xinet/physicallayer/wireless/vdes' -j5
opp_run_protocol_tests --load . -p inet -m debug --no-build -w '^tests/protocol/ais$'
```

The wrapper ran from the available `opp_repl` source checkout with its Python dependencies and the 6.5.0 tools on `PATH`. The build and tests exited zero. The test phase took 47.89 seconds with each fixture's own seed, duration and case settings. The local artifacts are `ais-baseline-rebuild-65.log` and `ais-baseline-protocol-65.log` under `~/workspace/.codex-artifacts/inet-vdes-implementation/`. An earlier 6.4 toolchain run stopped in two cases on the unsupported `unused-entry-check` option before simulation.

## Standalone fixture map

Follow the [features](../../protocol/vdes/features.md) to their source statements and the [checks](../../protocol/vdes/checks.md) to the expected observations. The rows identify selected cases by zero-based run number.

On 2026-12-22, the five fixtures then listed for VDES-C-PRIORITY, VDES-C-SHIP and VDES-C-SHARING passed through `tests/run-test` in both debug and release mode with ARDORA `6882c219` and INET `fc85ff9`. The remaining rows identify test sources only. A passing fixture supports the observations in its row within the stated limits.

| Feature | Check | Fixture | Runs | Evidence boundary |
| --- | --- | --- | --- | --- |
| VDES-F-PRIORITY | VDES-C-PRIORITY | [M20922VdesAisAsmPriority](../../../../../tests/protocol/vdes/M20922VdesAisAsmPriority.test) | 0–2 | AIS versus ASM, including reversed arrival order. |
| VDES-F-PRIORITY | VDES-C-PRIORITY | [M20922VdeTerPriority](../../../../../tests/protocol/vdes/M20922VdeTerPriority.test) | 0 | AIS, designated ASM and eventual terrestrial access. |
| VDES-F-PRIORITY | VDES-C-PRIORITY | [M20922VdeTerServiceArea](../../../../../tests/protocol/vdes/M20922VdeTerServiceArea.test) | 1–3 | Queued ASM defers for bulletin reception and for a local AIS transmission before using the next free slot. |
| VDES-F-PRIORITY | VDES-C-PRIORITY | [M20922VdesLateAisCommitment](../../../../../tests/protocol/vdes/M20922VdesLateAisCommitment.test) | 0–4 | Late occupancy at the first and interior slots of an advertised continuation. |
| VDES-F-PRIORITY | VDES-C-PRIORITY | [M20922VdesAisAsmCandidateRules](../../../../../tests/protocol/vdes/M20922VdesAisAsmCandidateRules.test) | 0–16 | Compare single-slot and three-slot tiers across AIS channels. Vary successive shore positions at startup and check the reserved slot and its neighbors. |
| VDES-F-PRIORITY | VDES-C-PRIORITY | [M20922VdeTerShortAckWindow](../../../../../tests/protocol/vdes/M20922VdeTerShortAckWindow.test) | 0–6 | Addressed terrestrial response, bulletin and unopposed ASM controls. Runs 4–6 also check socket expiry one tick before, at and after ACK delivery by the radio. |
| VDES-F-PRIORITY | VDES-C-PRIORITY | [VdesFleetLoad](../../../../../tests/protocol/vdes/VdesFleetLoad.test) | 0–7 | Check shared transmitter use, Class A position cadence and per-ship delivery during [sustained AIS and terrestrial VDE overload](../../../../../tests/protocol/vdes/fleet-load.md) and recovery. The fairness bounds apply to these workloads only. |
| VDES-F-SHIP | VDES-C-SHIP | [M20922VdeSatPriority](../../../../../tests/protocol/vdes/M20922VdeSatPriority.test) | 0 | AIS, ASM and TER commitments defer satellite access to slot 2895. Simultaneous four-way arbitration remains open. |
| VDES-F-FRAME | VDES-C-FRAME | [M20922AsmFrameEncoding](../../../../../tests/protocol/vdes/M20922AsmFrameEncoding.test) | 0 | Check fifteen missing-block bits and reject independently checksummed reserved-field mutations. |
| VDES-F-FRAME | VDES-C-FRAME | [M20922VdeTerFrameBoundaries](../../../../../tests/protocol/vdes/M20922VdeTerFrameBoundaries.test) | 0 | Check terrestrial block sizes, bulletin fragments and invalid combinations. Vary control status, quota and the nine-bit random access interval across the byte boundary. |
| VDES-F-TIMING | VDES-C-TIMING | [M20922AsmPhyTiming](../../../../../tests/protocol/vdes/M20922AsmPhyTiming.test) | 0–1 | Compare all six terrestrial modes on both frequencies for 16 kHz bandwidth, 248, 504 or 760 symbols at 9600 symbols per second and every received application bit. |
| VDES-F-ACCESS | VDES-C-ACCESS | [M20922AsmRatdma](../../../../../tests/protocol/vdes/M20922AsmRatdma.test) | 0–34 | Compare actual access under competing reservations. Change the latest shore position while keeping the transmitter draw and window fixed. |
| VDES-F-ACCESS | VDES-C-ACCESS | [M20922AsmMitdmaChain](../../../../../tests/protocol/vdes/M20922AsmMitdmaChain.test) | 0–13 | Check contested continuation slots, queued reservation bits and radio timing, quiet time and channel selection. |
| VDES-F-ACCESS | VDES-C-ACCESS | [M20922AsmLiveRatdma](../../../../../tests/protocol/vdes/M20922AsmLiveRatdma.test) | 0–16 | Compare controlled probability draws and a late reservation with and without a replacement. |
| VDES-F-ACCESS | VDES-C-ACCESS | [M20922AsmFatdma](../../../../../tests/protocol/vdes/M20922AsmFatdma.test) | 0–5 | Check refresh, expiry, range and repeated 15-slot blocks separated by 1125 slots. |
| VDES-F-ACCESS | VDES-C-ACCESS | [M20922AsmMitdmaPeriodic](../../../../../tests/protocol/vdes/M20922AsmMitdmaPeriodic.test) | 0–4 | Check recurring announcements at 300, 4499 and 4500 slots and two requests queued before the first coded or uncoded burst. |
| VDES-F-ACCESS | VDES-C-ACCESS | [M20922AsmNetworkEntry](../../../../../tests/protocol/vdes/M20922AsmNetworkEntry.test) | 0–14 | Check startup silence, expired requests and first transmission. Check both channels in every startup slot, replay completed sessions and vary the addressed peer. |
| VDES-F-LOAD | VDES-C-LOAD | [M20922AsmQuietTime](../../../../../tests/protocol/vdes/M20922AsmQuietTime.test) | 0–4 | Thresholds and zero-load control. Separate retry budgets need another check. |
| VDES-F-LOAD | VDES-C-LOAD | [M20922AsmChainQuietAndDuty](../../../../../tests/protocol/vdes/M20922AsmChainQuietAndDuty.test) | 0–3 | Measure silence after the last block at three loads and count occupied slots across a rolling minute. |
| VDES-F-LOAD | VDES-C-LOAD | [M20922AsmLoadWindow](../../../../../tests/protocol/vdes/M20922AsmLoadWindow.test) | 0–7 | Check quiet time at 224 and 225 detected slots per channel, including a three-slot burst with only two slots inside the 2250-slot window. |
| VDES-F-ADDRESS | VDES-C-ADDRESS | [M20922AsmAddressedDelivery](../../../../../tests/protocol/vdes/M20922AsmAddressedDelivery.test) | 0–1 | Individual replies and session separation on both ASM channels. |
| VDES-F-ADDRESS | VDES-C-ADDRESS | [M20922AsmBroadcastDelivery](../../../../../tests/protocol/vdes/M20922AsmBroadcastDelivery.test) | 0–15 | Check Message 0 bytes, immediate VDM sentences and socket delivery of seven AIS types. Compare automatic repetition and state clearing with a passive control. |
| VDES-F-ADDRESS | VDES-C-ADDRESS | [M20922AsmGeographicalMulticast](../../../../../tests/protocol/vdes/M20922AsmGeographicalMulticast.test) | 0–4 | Recipients at the transmitted area edges. |
| VDES-F-ADDRESS | VDES-C-ADDRESS | [M20922AsmRetransmission](../../../../../tests/protocol/vdes/M20922AsmRetransmission.test) | 0–3 | Selective retries and block identity. |
| VDES-F-ADDRESS | VDES-C-ADDRESS | [M20922AsmRetryAllowance](../../../../../tests/protocol/vdes/M20922AsmRetryAllowance.test) | 0–6 | Count retry slots across sessions. A mixed run combines 30 ordinary slots with 22 addressed retry slots in one minute. |
| VDES-F-ADDRESS | VDES-C-ADDRESS | [M20922AsmScheduledMessages](../../../../../tests/protocol/vdes/M20922AsmScheduledMessages.test) | 0–1 | Compare scheduled repeat bits and verify recovery before replaying both blocks 1190 seconds later. Require one delivery per peer. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerPhyTiming](../../../../../tests/protocol/vdes/M20922VdeTerPhyTiming.test) | 0 | Link IDs 11 and 17. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerTbbChannels](../../../../../tests/protocol/vdes/M20922VdeTerTbbChannels.test) | 0–1 | Bulletin acquisition on 1024 and 2024 followed by mobile access. Four named controls check channel bandwidth and message compatibility with Link IDs 11 and 17. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerContinuation](../../../../../tests/protocol/vdes/M20922VdeTerContinuation.test) | 0–7 | Full-frame boundary in both directions, contention and scripted and actual EDN 3 under exhaustion. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerAckLoss](../../../../../tests/protocol/vdes/M20922VdeTerAckLoss.test) | 0–6 | Consecutive fragment losses, three generations of feedback and exact timeout after three missing acknowledgments. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerAutonomousFreeLanes](../../../../../tests/protocol/vdes/M20922VdeTerAutonomousFreeLanes.test) | 0–5 | Exercise each of five peer allocation choices in isolation and check 30 exchanges using ordinary draws. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerCqi](../../../../../tests/protocol/vdes/M20922VdeTerCqi.test) | 0–8 | Quantization and averaging of controlled channel-quality indications. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerLateRacRetry](../../../../../tests/protocol/vdes/M20922VdeTerLateRacRetry.test) | 0–2 | Observe conflicting AIS bursts and count random draws for exhaustion and recovery on the final attempt. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerRacTiers](../../../../../tests/protocol/vdes/M20922VdeTerRacTiers.test) | 0–8 | Compare sufficient first-tier candidates with seven first-tier candidates and a single addition from each lower tier. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerSameFrameGrant](../../../../../tests/protocol/vdes/M20922VdeTerSameFrameGrant.test) | 0 | Invalid zero-delay assignments and later valid grants. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerTbbDualLeg](../../../../../tests/protocol/vdes/M20922VdeTerTbbDualLeg.test) | 0–2 | Lower and upper bulletin reception, selection, activation and expiry. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerDuplexMapping](../../../../../tests/protocol/vdes/M20922VdeTerDuplexMapping.test) | 0–1 | Observe both data directions and seven acknowledged shore requests queued across frames. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerAutonomousResourceReuse](../../../../../tests/protocol/vdes/M20922VdeTerAutonomousResourceReuse.test) | 0–76 | Match the first RAC search to activation, sweep 69 ranks and check late AIS reservations near and far from shore. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerFragmentLoss](../../../../../tests/protocol/vdes/M20922VdeTerFragmentLoss.test) | 0–6 | Selective requests, three-frame feedback and sender retries. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerFragmentation](../../../../../tests/protocol/vdes/M20922VdeTerFragmentation.test) | 0–5 | Fragment counts, types, lengths and sequence wrap. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerOverlappingTbb](../../../../../tests/protocol/vdes/M20922VdeTerOverlappingTbb.test) | 0–4 | Sample two incumbent boards through the overlap and check delivery to the new shore after exit. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerResourceRelease](../../../../../tests/protocol/vdes/M20922VdeTerResourceRelease.test) | 0–1 | Signaling and channel release. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerResourceRequest](../../../../../tests/protocol/vdes/M20922VdeTerResourceRequest.test) | 0–3 | Check activation delays and a second grant for the same vessel and frame. Correlate actual data and acknowledgment with the first grant. |
| VDES-F-TER | VDES-C-TER | [M20922VdeTerTbbReception](../../../../../tests/protocol/vdes/M20922VdeTerTbbReception.test) | 0–12 | Invalid bulletin controls and access under a valid board. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatUplinkSession](../../../../../tests/protocol/vdes/M20922VdeSatUplinkSession.test) | 0–2 | Assigned unsigned uplink only. |
| VDES-F-SAT | VDES-C-SAT | [VdeSatBulletinDetector_1](../../../../../tests/unit/VdeSatBulletinDetector_1.test) | 0 | Scan 25 bins for four preambles and their subsets. On one carrier with one code, vary the dominant delay among four arrivals. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatTraining](../../../../../tests/protocol/vdes/M20922VdeSatTraining.test) | 0–14 | Compare isolated and overlapping senders, verify four code and delay peaks at 1 ms spacing and rotate the leading sender at 100 ms spacing. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatInterference](../../../../../tests/protocol/vdes/M20922VdeSatInterference.test) | 0–3 | Decoded bulletin starts at controlled offsets and powers. Multi-signal waveform detection is outside the profile. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatShortDownlink](../../../../../tests/protocol/vdes/M20922VdeSatShortDownlink.test) | 0–4 | Reply or timeout before the second short transmission, with distinct deliveries. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatDownlinkAckHistory](../../../../../tests/protocol/vdes/M20922VdeSatDownlinkAckHistory.test) | 0–9 | Check three ACK masks, losses and retries, including two concurrent sessions with different missing fragments. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatDownlinkAckLimit](../../../../../tests/protocol/vdes/M20922VdeSatDownlinkAckLimit.test) | 0–7 | Six-fragment downlink with consecutive and separated ACK losses, limits one through four, and exact stop deadlines. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatUplinkAckHistory](../../../../../tests/protocol/vdes/M20922VdeSatUplinkAckHistory.test) | 0–5 | Two concurrent uplinks, 30 and 90 positions per subframe, full message 13 masks across rollover and fragment retry limits. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatUplinkAckRollover](../../../../../tests/protocol/vdes/M20922VdeSatUplinkAckRollover.test) | 0–9 | Compare allocated burst positions, retransmitted bytes and acknowledgment history at the 200-burst boundary under continued allocation. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatRacDraw](../../../../../tests/protocol/vdes/M20922VdeSatRacDraw.test) | 0–137 | Check all 37 forced indices on default and custom boards, plus 64 ordinary draws on the default board, against RF opportunities and delivered data. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatReallocation](../../../../../tests/protocol/vdes/M20922VdeSatReallocation.test) | 0–2 | Reassign a channel to a different ship or session during transfer. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatChannelPairs](../../../../../tests/protocol/vdes/M20922VdeSatChannelPairs.test) | 0 | Check channel pairs and guard intervals, including both boundaries of a custom 90-slot DC interval over two minutes. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatGuardSlots](../../../../../tests/protocol/vdes/M20922VdeSatGuardSlots.test) | 0–8 | Check clean reception, guard exclusion, bulletin transmission and activation. Isolate the uplink that blocks the first bulletin at 2000 and 3000 km and bracket the transition at 1827 and 1828 km. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatMacVersion](../../../../../tests/protocol/vdes/M20922VdeSatMacVersion.test) | 0–4 | Change board versions and optional RAC modes. Check the default Link ID 20 one-byte service and version-specific quota. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatModes](../../../../../tests/protocol/vdes/M20922VdeSatModes.test) | 0 | Compare independent blocks for fragments, paging, grants, short acknowledgments and data. Check types 24–28 with all five payload octets on Link 20. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatPaging](../../../../../tests/protocol/vdes/M20922VdeSatPaging.test) | 0–8 | Verify autonomous ordinary and simplified 5 W paging responses, downlink quality, mismatched identities and retries. |
| VDES-F-SAT | VDES-C-SAT | [M20922VdeSatSbbEncoding](../../../../../tests/protocol/vdes/M20922VdeSatSbbEncoding.test) | 0 | Bulletin fields, resource maps and signature bytes. |
| VDES-F-SHARING | VDES-C-SHARING | [M20922VdesTerSatelliteSharing](../../../../../tests/protocol/vdes/M20922VdesTerSatelliteSharing.test) | 0–4 | Check default upper-band peer delivery during a pair C uplink. Compare a live lower-band allocation with terrestrial-only and satellite-only data controls. |
| VDES-F-SHARING | VDES-C-SHARING | [M20922VdesSharedMode28](../../../../../tests/protocol/vdes/M20922VdesSharedMode28.test) | 0–62 | Compare pairs C and A under active, renewed and expired grants. Runs 11–14 check ship reception against duplex upper data and reply allocations. Runs 15–26 compare terrestrial application delivery during satellite overlap, after power changes and after access deferral with and without shore control. Runs 27–28 move the satellite downlink to pair A at the same power and time. Runs 29–51 check upper bulletin protection, arrival boundaries, automatic pair A selection, fragmentation and delivery at 1 and 10 km. Runs 52–62 check live upper grants and footprint limits. Read six advertised channel pairs and compare A/C grants with actual bursts. |
| VDES-F-SHARING | VDES-C-SHARING | [M20922VdesSharedInterference](../../../../../tests/protocol/vdes/M20922VdesSharedInterference.test) | 0–65 | Check 89 frames per condition at two ranges and six inclined angles. Compare modeled spectral power with independent integration and isolate co-channel outages. |
| VDES-F-SHARING | VDES-C-SHARING | [M20922VdesUncoordinatedSharing](../../../../../tests/protocol/vdes/M20922VdesUncoordinatedSharing.test) | 0–191 | Match ship-to-ship slots and arrival times across six policies, four link settings and eight access seeds. Check losses by message ID and arrival order. Require identical satellite bursts, retries and delivery times across four shared powers. See [results and scope](../../../../../audit/conformance-current/v55-uncoordinated.md). |
