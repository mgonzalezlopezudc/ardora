# ARDORA standards assessment at 3dd5a24c

**Keep the multi-satellite and status-reporting limits explicit.** A
competing grant can still redirect a satellite transfer when the ship
receives identical signals from two transmitters. A short return contact
can also leave a requested status report unsent. The tests reproduce both
limits. The satellite profile needs an origin discriminator or an operating
restriction, and enabling status reports needs a deployment decision.

The 31 December 2026 assessment covers the implementations and executable
inputs in [3dd5a24c](https://github.com/mgonzalezlopezudc/ardora/commit/3dd5a24c26685df766d1604677f56ee02ab6ffaf).
The comparison starts from [59230c4a](qualification-2026-12-31.md).
This report includes the subsequent review of the same observations and
identifies the additional shore-station comparisons separately.

## M1. What changed in the model?

- **AIS.** Shore random access now respects a foreign base's Message 20
  reservation when a matching Message 4 supplies an in-range position.
  Both shore and mobile range checks use the stored base report. Authorized
  fixed access remains available. Runs 22–27 of Binary8Fatdma exercise
  reception, slot choice and transmission. The [range and expiry comparisons](../../evidence/model/ais/qualification.md#range-and-expiry-at-a-shore-station)
  test adjacent encoded latitudes and the next recurring block. They leave
  the separate Class B carrier-sense interpretation open.
- **BPv7.** The agent exposes Reassembly pending by complete fragment
  identity. [Cases 40–41](../../evidence/model/dtn/lifecycle.md#local-fragment-reassembly)
  distinguish a pending byte-zero fragment from one that closes the last
  gap. Completion releases the other contributing holds and preserves a
  second incomplete identity until expiry. The test observes the delivered
  bytes and holds. The identity of the internal reconstructed record
  remains unobserved (BP5-092).
- **VDE-SAT.** In [PeerIsolation runs 18–19](../../evidence/model/vdes/qualification.md#can-another-satellite-change-an-active-transfer)
  two moving radios produce matching Type 12 bytes, training code and
  arrival time. Either sender moves all 42 fragments to channel 6. At the
  same 250 ns tolerance, run 20 rejects a separated rival and delivers
  3,000 bytes on channel 7. A narrower time window cannot identify two
  coincident grants. V5S-036 stays partial. V5S-004 also needs a ruling
  on the distinction between a final loss report and a retry request.

## M2. Mandatory decisions

Of the original 45 selected decisions, 12 gained verified evidence and
33 retain [specific follow-up checks](partial-checks.csv). These 33
comprise 24 BPv7, four AIS, three TCPCLv4 and two VDES decisions.
Across the full register, 525 of 746 mandatory decisions have verified
observations, 33 have partial evidence, 70 are conditional and 118 fall
outside the selected profiles.

| Evidence | Newly verified decisions |
| --- | --- |
| Foreign reservations and fragment retention | I2C-085, BP5-069, BP5-093 |
| TLS peer identity, handshake and rejection | TC4-070, TC4-078, TC4-086, TC4-090, TC4-092, TC4-093, TC4-099 |
| Fresh authentication and renegotiation on a new session | TC4-058, TC4-126 |

The [independent TCPCL peer](../../evidence/model/dtn/tcpclv4-qualification.md)
exposed an active endpoint accepting a key-agreement-only leaf. Both
roles now require digital signature permission when Key Usage is present
and return `bad_certificate` on path or policy rejection. Restarting the
active adapter at the original address requires fresh authentication.
The retained 76-byte bundle changes from segments of 32, 32 and 12 bytes
to four of 16 and one of 12. A different node credential is refused.
Automatic recovery, the full certificate policy and refusal during a
partially written segment remain outside these comparisons.

BP5-006 moved from pending to partial. The [report burst](../../evidence/model/dtn/origination.md#status-report-policy)
generated three reports. The longer return contact carried 261 bundle
bytes. Closing at 1.2 s allowed two submissions totaling 174 bytes.
Keep the defaults disabled until the operator assesses report types,
burst frequency, overhead, reverse capacity and competing traffic.

## M3. Which conditions change applicability?

The [AIS](../../evidence/model/ais/source-review.md),
[VDES](../../evidence/model/vdes/source-review.md),
[JANUS](../../evidence/model/janus/campaign.md#three-source-questions)
and [DTN](../../evidence/model/dtn/profile-review.md) reviews leave
20 source questions and two choices of external guidance open. The
[conditional register](mandatory-checks.csv) has 55 mandatory VDES,
ten TCPCLv4 and five BPv7 decisions. Including the other decision types,
1,476 conditional entries fall into 121 groups. Select the station role,
mode, enabled options and applicable edition before activating a group.
A local interpretation cannot resolve an ambiguity in the publication.

## M4. Verification depth

The [seven profiles](../../evidence/conformance/depth.md) demonstrate
survey depth. AIS, ASM, VDE-TER and JANUS target dynamics. VDE-SAT, BPv7
and TCPCLv4 target edge. The next level requires an explicit inventory of
normal paths and boundaries with a verdict on each. A reproducible loss
can provide useful depth evidence while leaving a requirement unsatisfied.

## M5. Evidence beyond mandatory decisions

The original 74 partial and 1,221 mapped decisions now have 37 verified
observations, 85 partial observations and 1,173 outstanding reviews.
All 1,173 have a related fixture sharing the statement and check.
None received a verdict from that association alone. To reproduce the
screening, join each exported decision's statement and check IDs to
[observations](observations.csv), then distinguish rows naming the
decision itself from other rows using the same check.

- Reversing two queued AIS binary messages reverses their order behind
  safety traffic (I2N-048). The receive queue and full four-level order
  still need direct evidence (I2N-047).
- A repeated BPv7 suffix cannot fill a one-byte gap. Cases 14–15 of
  BundleReassembly distinguish the complete and incomplete payloads.
  An earlier overlapping byte survives, including when a new prefix
  arrives first after expiry in case 38 (BP5-090 and BP5-091).
- [JANUS](../../evidence/model/janus/campaign.md) adds comparisons for
  application bits, tones, scheduling, contention and environmental
  requests. The [DTN review](../../evidence/model/dtn/profile-review.md)
  limits the RFC 9173 results to the tested parameter encodings.
- The [VDES review](../../evidence/model/vdes/source-review.md) separates
  the scripted 1024 and 2024 frequency assignments from monitoring policy.
  The observed order of AIS, ASM and terrestrial transmissions and the
  deferred satellite opportunity give partial evidence for MSC.593(111).
  A live four-service contest and broader AIS coverage remain open.

Across all 4,663 decisions, the [status report](../../evidence/conformance/status.md)
now records 793 verified and 118 partial decisions. Fourteen previously
partial decisions became verified, 35 pending decisions became verified
and 14 pending decisions gained partial evidence.

## M6. Signal and traffic limits

| Comparison | Observation and limit |
| --- | --- |
| [AIS filter and acquisition](../../../../audit/standards/check_ais_filters.py) | The half-power bandwidth products bracket 0.4 and 0.5 within two frequency bins at 16 and 32 samples per bit. With seeds 5930–5932, noise alone produced zero acquisitions in 384 trials. At 10 dB all 384 frames decoded correctly. At 0 dB the receiver acquired 339 and decoded only 11 correctly. This is an offline reference check. |
| [JANUS Band A](../../../../audit/janus/README.md#time-varying-band-a-replay) | Three paired synthetic vectors decoded exactly with seed 9174. The largest onset error was one sample. Truncating cargo triggered the length check. Combined noise, drift and echo cannot identify the effect of each impairment or qualify a field modem. |
| [V55 sharing](../../evidence/model/vdes/sharing-sensitivity.md) | The 432 runs per build produced matching 23,364-line event streams. At 1 km and 3.125 W satellite power, terrestrial links at 2 and 3 µW each lost 16 of 192 messages. At 4 µW all 192 arrived. Other traffic patterns and receiver margins require separate trials. |

## M7. Reproducing the paired replay

The [selection and digests](qualification-3dd5a24c.csv) cover 221 native
fixtures and two Python drivers in each mode. Each build passed 3,850
native runs and 52 TLS cases. The native selections include entire
fixture sweeps. The observation ledger narrows them to the cases used
for each decision. TLS selections index the ordered cases in the
[campaign runner](../../enforcement/campaign.py), eight two-node and
44 independent-peer cases. Repetitions and the eight supplemental AIS
runs per mode are excluded from the totals.

The run used OMNeT++ 6.5.0, INET 4.8.0, Python 3.14 and OpenSSL 3.5.5.
Seeds, timing tolerances and scenario parameters belong to the
[pinned inputs](inputs.sha256). The TLS drivers generate temporary
credentials. The library hashes identify the builds used here.

The release batch began before publication. Its 216 original native
fixtures, five additions and TLS drivers were checked against the
published inputs. Once other source edits appeared in the working tree,
the full native debug replay and a repeat of the last 11 short release
fixtures used an isolated checkout of the candidate and the same
libraries. The release manifest was assembled from the individual pass
records after checking the complete fixture set and hashes. The V55
event digest in each mode was
`cbfa74e3f7d2634252b3c761ccf6c347d2d5ed770e81a802f7400c5a11719839`.

The [eight negative controls](../../enforcement/campaign_controls.py)
produced the expected diagnostic in each build. These include a two-slot
reservation shift, premature release of an unrelated hold, a return
contact extended by one microsecond and a wider satellite acceptance
window. A one-slot shift still overlapped the two-slot request, so that
perturbation was insufficient to test the expected rejection.

With both modes built at the candidate revision and the project
environment active, use fresh output directories for each replay.

```bash
python3 doc/project/enforcement/campaign.py --replay out/paired --jobs 6
python3 doc/project/enforcement/campaign_controls.py out/controls
python3 -B audit/standards/check_ais_filters.py
python3 -B audit/janus/waveform.py check
python3 -B audit/janus/channel_check.py
```

The [candidate CI run](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52990796363)
passed all 11 jobs, including the shared standards workflow pinned to
`bc7df386279140d975f961ad8df1c8a27d6c7645`.
