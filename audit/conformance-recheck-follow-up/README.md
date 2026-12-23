# Follow-up on the 13 black-box findings

**Class A entry failed in runs 3 and 9 in both builds.** The new
joint-channel check exposed this discrepancy. The other 14 targeted
fixtures passed in both builds, including all six shore-command cases.
All 32 supplementary TLS runs passed.

This follow-up covers the [13 findings](../conformance-recheck/findings.csv)
at test revision `8252cd44`. It preserves the [previous 377-file review](../conformance-recheck/README.md)
as a historical snapshot. Changes are confined to tests, verification
scripts and documentation. No ARDORA implementation was inspected or
changed in this follow-up.

## Why the two entry runs fail

At two-second reporting intervals the nominal increment (NI) is 75 slots.
Under ITU-R M.1371-6 Annex 2, Table 16, successive nominal slots on one
channel are 150 slots apart. The second channel's nominal start is the
first channel's start plus 75 slots. Each observed transmission constrains
the nominal slot to within 10% of NI. Intersecting those ranges across
15 transmissions gives one feasible range per channel.

| Run | Seed | First channel | First range shifted by 75 | Second channel | Gap |
|---|---:|---|---|---|---:|
| 3 | 1 | 2253–2256 | 2328–2331 | 2336–2337 | 5 slots |
| 9 | 4 | 2258 | 2333 | 2336–2339 | 3 slots |

For example, even the latest first-channel origin in run 3 would put
the second origin at 2331. Its earliest feasible value is 2336. Each
channel separately fits the observed reports, which explains why the
earlier test passed. The traces establish the incompatibility. They
cannot identify which internal scheduling decision caused it.

Run the [fixture](../../tests/protocol/ais/M13716AisClassAEntry.test)
in an initialized ARDORA environment. Both commands currently exit
nonzero. Each runs all ten cases, including the eight passing controls.

```sh
MODE=debug tests/run-test tests/protocol/ais/M13716AisClassAEntry.test
MODE=release tests/run-test tests/protocol/ais/M13716AisClassAEntry.test
```

## Disposition of each finding

Fixture numbers refer to the [original fixture index](../conformance-recheck/tests.csv).
Each passing result below was exercised in both builds unless stated otherwise.

| Finding | Result | Evidence and limits |
|---|---|---|
| R01 | Passed | [101](../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test) checks the entire retained set against every feasible origin within seven slots of the old RF start. One origin must explain the whole set. The test still requires both new and retained allocations as a scenario control. |
| R02 | Failed | [116](../../tests/protocol/ais/M13716AisClassAEntry.test) enforces the joint offset. The two failures above remain visible. Random selection probabilities are outside this comparison. |
| R03 | Passed | [124](../../tests/protocol/ais/M13716AisClassBCsSynchronization.test) replaces the 10 µs limit with three bit periods. Seven source identities exercise the 60 s rolling mean. Using only the latest source would miss the first mean by 480 µs. Keeping expired samples would miss the second by about 343 µs. Both exceed 312.5 µs. |
| R04 | Passed | [127](../../tests/protocol/ais/M13716AisClassBSoCongestion.test) expands the decoded Message 20 blocks by frequency, offset, increment and lifetime. It counts overlaps once and allows unreserved shore bursts in an upper bound. Both bounds must give the same busy and quiet decisions. Frame completion, fourth-frame transitions and recovery are checked against the clock. |
| R05 | Passed | [153](../../tests/protocol/ais/M13716AisShoreChannelManagement.test) requires matching base position and broadcast identifiers. Two distances bracket 120 NM while the ship stays in the region. Addressed controls cover the right and wrong recipient with a stored region and the right recipient without one. A2-4.1 requires the stored region. |
| R06 | Open at waveform level | JANUS signal times cannot reveal encoded or interleaved symbol values. J08 remains partial. An independently observable symbol sequence is required to compare with a reference vector. |
| R07 | Passed | [332](../../tests/protocol/vdes/M20922VdesSharedMode28.test) explicitly selects five variants. The [shared helper](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h) checks exactly one delivery, both endpoints and all 500 varying bytes. The two other scenarios using the same branch, 331 and 333, also passed. |
| R08 | Passed | [195](../../tests/protocol/maritime/MarineAdaptiveDtn.test) checks source ID, sequence, sample time, text and maximum age at handoff and delivery. [204](../../tests/protocol/maritime/MarineObservationBatch.test) independently encodes every expected item, compares sent and received bytes in order, and requires silence after both crash cases. |
| R09 | Passed | [091](../../tests/protocol/acoustic/TLohiPilotContenderCount.test) compares remote pilot arrival identities with each slot's count, verifies pilot frequencies and requires one distinct payload length per sender. This deterministic layout does not establish detection behavior at marginal power. |
| R10 | Passed | [001](../../tests/module/AcousticChannelBinding_1.test) and [016](../../tests/module/AcousticSlotConfiguration_1.test) check serial run order and the matching ordered diagnostics. The valid binding must pass in run zero. Cases sharing the same diagnostic remain indistinguishable by message alone. |
| R11 | Passed | [002](../../tests/module/AcousticFamaPhyFraming_1.test) and [344](../../tests/unit/AcousticFamaFrame_1.test) require enabled comparisons. The disabled branches now emit the harness skip marker. |
| R12 | Unresolved | Licensed NMEA 0183 v4.30 definitions remain unavailable. Local vectors cannot establish the licensed sentence rules. |
| R13 | Passed for the wire peer | The [peer](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) keeps a duplicate transport descriptor open through negative cases and requires EOF. The [relay](../../doc/project/evidence/model/dtn/tcpcl-tls-relay.test) must independently record simulated TCP peer closure. The separate [two-node controls](../../doc/project/evidence/model/dtn/verify_tcpcl_tls.py) still use counters. Both scripts reject optimized Python execution. |

## Validation scope

The replay selected 13 edited native fixtures and two additional users
of the changed satellite scenario. Each build produced 14 passing fixture
selections, one failing selection and zero skips. The 30 selections
exclude exploratory runs. The TLS checks comprise eight two-node and
eight independent peer cases per build.

Five temporary release controls challenged the checks. Substituting
the wrong expected diagnostic in each acoustic fixture and swapping
two expected sample values in the batch fixture caused all three
post-run checks to fail. Forcing each FAMA guard off produced one
skip and zero passing fixtures in each invocation. The harness can
return success for a skipped selection, so the skip count matters.
