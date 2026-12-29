# VDES Phase G test evidence

The 18 VDES test opportunities from the [Phase B
map](../../phase-b/requirements.csv) are mapped below to their executable
checks against ITU-R M.2092-2. The baseline is `45f3bb83` with the Phase G
fixture changes. All radio observations concern the packet-level model and
the configurations named by the fixtures.

| ID and clause | Discriminating comparison |
|---|---|
| V06 · A3-4.3.6 | In cases 23 and 24, the same early RF interval on ASM 2 carries either ordinary traffic or an MITDMA announcement of the first remaining ASM 1 slot. Require the sender to hear the stimulus on ASM 2, check that only the announcement creates an exclusion, and compare the actual ASM 1 departures at slots 2723 and 2724. [Live RATDMA fixture](../../../tests/protocol/vdes/M20922AsmLiveRatdma.test) |
| V10 · A3-4.5.7.4–5 | Cases 17–22 leave twelve starts in the 235-slot interval. Force values just below, equal to and just above both 100/12 and 100/12 + (100 − 100/12)/12 percent. Distinguish acceptance or denial by the actual first, second or third departure slot. [Live RATDMA fixture](../../../tests/protocol/vdes/M20922AsmLiveRatdma.test) |
| V14 · A3-5.3 | In case 4, every copy of block 1 is lost. The receiver continues to return NACKs and the sender retransmits precisely three times, two blocks per attempt. Check every slot occupied by the retries against the rolling 22-slot exception, four correlated NACKs and absence of an extra retry or incomplete delivery. [Retransmission fixture](../../../tests/protocol/vdes/M20922AsmRetransmission.test) |
| V16 · A3-6.3.2–3, A3-7.6–8 | Count every RF departure by transmitter identity before decoding. A geographically addressed transmission and a repeat-enabled broadcast require zero departures from any listening station. An addressed exchange requires three departures from the intended receiver and none from either bystander, alongside the decoded reply checks. [Delivery probe](../../../tests/protocol/vdes/AsmDeliveryTestSupport.h) |
| V19 · A3-6.5.1 | Compare temporary candidate exhaustion relieved 170 s or 181 s after the original start. Require the positive run to begin its repeat before 180 s and the blocked run to finish with no new RF after it loses the start window. In both, watch until after the 20-minute completion horizon and verify one delivery at each receiver. The supported repeat is a single chain within a UTC frame, so the three-minute start limit and one-minute frame constrain completion well before 20 minutes in these cases. [Scheduled messages fixture](../../../tests/protocol/vdes/M20922AsmScheduledMessages.test) |
| V20 · A3-6.5.2, Table 23 | Case 5 transmits a NACK at the reserved return time with the correct destination, channel, session and valid block mask but a different source. Confirm that the sender receives it and never retries. Case 6 preserves the ordinary one-block-loss case but withholds first retry candidates for eight seconds. Require the same selective retry and delivery after that interval. The contention stimulus controls slot availability in the fixture. [Retransmission fixture](../../../tests/protocol/vdes/M20922AsmRetransmission.test) |
| V28 · A4-4.13, A4-4.9.7 | Verify the active board and mobile permission immediately before and after each of 38 relevant TDMA frame boundaries, the intermediate expiry at 90 s and received bulletin fragments. A future complete board, higher-priority transmit-disabled board, expired board and fallback have separate expected intervals. [Terrestrial bulletin fixture](../../../tests/protocol/vdes/M20922VdeTerTbbReception.test), [probe](../../../tests/protocol/vdes/VdeTerBulletinTestSupport.h) |
| V37 · A4-4.21–4.21.1 | Compare the six-hexslot board rule with a matching MAC control extending the interval to 40 hexslots. The latter must offer 18 choices starting from slot 260. Force the final draw and check the departure at 498 before the extended interval ends at 500, with a matching shore delivery. [RAC retry fixture](../../../tests/protocol/vdes/M20922VdeTerRacRetry.test) |
| V39 · A4-4.22 | Cases 77 and 78 keep the reuse rank at zero and move the competing grant from lane 4 to lane 2. Verify the grant reached the observer, enumerate the slot set excluding the occupied lane and observe the actual RF first use move from lane 2 to lane 3. This constrains the modeled mobile data-channel reuse option. [Autonomous reuse fixture](../../../tests/protocol/vdes/M20922VdeTerAutonomousResourceReuse.test) |
| V40 · A4-4.23 | Require the ship radio to have delivered the CRC-correct delay-zero grant and the valid replacement grant to its MAC. Compare their delay bytes at reception, forbid early data, and require assigned data, ACK and payload delivery only after the valid grant. [Same-frame grant fixture](../../../tests/protocol/vdes/M20922VdeTerSameFrameGrant.test), [allocation probe](../../../tests/protocol/vdes/VdeTerAllocationTestSupport.h) |
| V41 · A4-4.24 | Submit a second vessel's request while the original sole-lane grant is still pending. Require activation exactly three TDMA frames after the first activation, and observe request, grant, data, ACK and payload from the intended endpoints. The exact timing is a regression for the selected four-frame allocation delay and three-frame hold. [Resource release fixture](../../../tests/protocol/vdes/M20922VdeTerResourceRelease.test) |
| V43 · A4-4.26 | Start each of 150 ordinary draws with the five allowable autonomous lanes and require one grant, its assigned RF data, the ACK and the payload. Apply an equal-weight Pearson test across the measured logical lanes, in addition to the five forced-index controls. The threshold is a regression against conspicuous bias under the chosen random draw. [Free lanes fixture](../../../tests/protocol/vdes/M20922VdeTerAutonomousFreeLanes.test) |
| V46 · A5-3.5.1–4 | In case 5, use every fifteen-slot Link ID 32 opportunity of two later pair-A ASCs. Verify the ship's radio supplies all 12 decoded short messages to its MAC, including six addressed elsewhere. Require delivery of only the six addressed to the local ship. The sampled windows complement the existing BBSC, ASC and uplink cases. [Short downlink fixture](../../../tests/protocol/vdes/M20922VdeSatShortDownlink.test) |
| V52 · A5-3.14 | Require each of 259 ordinary draws to use a legal five-slot start reconstructed independently from the advertised pair-A subframes. Bin by measured RF departure, with an equal-weight Pearson test and forced controls at all 37 indices for the default and custom boards. Random coverage concerns the fixed tested map and seeds. [Satellite RAC draw fixture](../../../tests/protocol/vdes/M20922VdeSatRacDraw.test), [distribution checker](../../../tests/protocol/vdes/check-random-access.py) |
| V53 · A6-3 | In the former-shore and incumbent-shore controls, confirm the well-formed zero-quota MAC override actually reaches the vessel while the incumbent board is active. Only the incumbent's override can suppress the terrestrial short-data departure and its corresponding delivery. [Overlapping terrestrial bulletins fixture](../../../tests/protocol/vdes/M20922VdeTerOverlappingTbb.test) |
| V54 · A6-4 | Under live grants on the upper and lower legs, match each of the seven intended terrestrial fragments byte-for-byte between RF departure and the correct radio's receive path. Compare reception time against transmission end and require the complete application segment. This anchors protection in the terrestrial transfer while the satellite scenario separately checks pair choice, transmission, deferral or acknowledgment. [Lower-leg sharing fixture](../../../tests/protocol/vdes/M20922VdesTerSatelliteSharing.test), [upper-leg sharing fixture](../../../tests/protocol/vdes/M20922VdesSharedMode28.test) |
| V57 · A3-7.2, A3-7.9, Table 32 | Extract all 70 coordinate bits directly from the actual geographic multicast RF frame. Compare them to independent literal encodings for each rectangle, including a negative eastern longitude across the antimeridian. Pair this with delivery to inside and boundary receivers and silence from the excluded stations. [Geographic multicast fixture](../../../tests/protocol/vdes/M20922AsmGeographicalMulticast.test), [delivery probe](../../../tests/protocol/vdes/AsmDeliveryTestSupport.h) |
| V61 · A5-3.1.5, A5-3.5.1, A5-3.7, A5-3.10.1–2 | Observe version after each received SBB fragment or MAC control and at the adjacent ticks around scheduled activation and both expiries. Require acquisition only after six fragments, the future version at 150 s, rejection of the incomplete version, return to the predecessor at 210 s and fallback at 300 s. [Satellite bulletin fixture](../../../tests/protocol/vdes/M20922VdeSatSbbReception.test) |

The equal-weight access checks use fixed seeds, expected bin counts of 30
(terrestrial) and 7 (satellite), and the upper 0.1% Pearson chi-square
threshold for each number of bins. The forced-index cases exercise legal
candidate identity separately. The 150 ordinary terrestrial trials
produced the same counts in both builds, with 32, 28, 28, 27 and 35 grants
in lanes 1 through 5. The chi-square statistic was 1.533 against a cutoff of 18.467. The
distribution evidence applies to the configured candidate sets and seeds.

## Verification

The native runner uses OMNeT++ 6.5.0 and INET 4.8.0 with existing ARDORA
libraries. All 18 selected fixtures passed in debug and release, with
717 simulation runs per build.
Separate synthetic inputs exercised acceptance of balanced counts and
rejection of one-bin counts for both modes of the distribution checker.

| Fixture group | Fixtures | Runs per build |
|---|---:|---:|
| ASM live RATDMA, geographic multicast, addressed delivery, scheduled messages, retransmission and retry allowance | 6 | 50 |
| Terrestrial RAC retry, bulletin reception, overlapping bulletins, same-frame grant, resource release, autonomous free lanes and autonomous resource reuse | 7 | 259 |
| Satellite bulletin reception, short downlink, RAC draw, lower-leg sharing and Shared Mode 28 | 5 | 408 |
| **Total** | **18** | **717** |

Every changed test helper has a representative in this selection. The
verification covers the tested profiles and the fixtures listed here.
