# ARDORA conformance verification

**The four missing Class A reservations are resolved.** The
[migration replay and P1 reassessment](migration.md) traces each
[original failure](p1.md) to a peer-decoded report and checks both
channels leading recovery. Of the twelve priority requirements, four
now have direct coverage within scope and eight remain partial.

This report builds on the [independent review](../conformance-recheck/README.md),
the [13-finding follow-up](../conformance-recheck-follow-up/README.md)
and the [entry correction](https://github.com/mgonzalezlopezudc/ardora/commit/ce58383e2c67620b22c5105561f6db48b2fbddbc).
The earlier assertion groups and their line numbers belong to their
original snapshots. The production investigation was separate from the
black-box reviews.

## Earlier Class A entry correction

The scheduler used the actual selection on each channel to establish
that channel's first nominal slot. A late choice could therefore move
the second channel's entire schedule. ITU-R M.1371-6 Annex 2, Table 16
relates the nominal origins by one nominal increment (NI). For a
two-second interval NI is 75 slots. In the old run 3, the first range
shifted by 75 ended at slot 2331, but the second range began at 2336.

The [scheduler](../../src/ardora/linklayer/ais/AisMac.cc) now derives
the second nominal start from the first channel's stored recurrence,
subtracting one frame and adding one NI. With randomized entry the
drawn origin survives selection at either edge. With deterministic
entry the first selected slot anchors both channels. A blocked second
window yields to the first channel's advertised slot.

| Check | Observation |
|---|---|
| [Class A entry](../../tests/protocol/ais/M13716AisClassAEntry.test) | The unchanged test requires a common feasible origin, exact kept increments, final zero and the transition to Message 1. Both two-second failures disappeared. |
| [Controlled entry selection](../../tests/protocol/ais/M13716AisEntrySelection.test) | All six edge cases observe the second radio start against the chosen nominal origin. |
| [Slot reuse](../../tests/protocol/ais/M13716AisSlotReuse.test) | Both fully reserved channels silence the nearby vessel. Reserving only B leaves two reports on A, decoded at the shore at the advertised separation. |
| [Migration](../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test) | The corrected seed produces 28 prior allocations instead of 29. Each still needs a matching retention or release, with recurrence checked separately. |
| [Equipment conflict](../../tests/protocol/vdes/M20922VdesAisMigrationConflict.test) | The clear trace shows a retirement at slot 12151, or 324.026666666667 s. The paired ASM conflict targets that slot and must suppress the retirement while still allowing recovery. |

The earlier migration controls used one Class A seed. The new recovery
cases use three. The two-channel
comparison constrains the observed slot geometry and cannot establish
the distribution of random choices. A17 therefore remains partial.

## Coverage and priorities

The [requirements ledger](requirements.csv) retains all 177 original
IDs, including exclusions. Both modes have the same classifications.

| Coverage | Before entry follow-up | After entry follow-up | After P1 |
|---|---:|---:|---:|
| Covered within scope | 18 | 20 | 24 |
| Partially covered | 151 | 149 | 145 |
| Outside the selected profile | 7 | 7 | 7 |
| Unresolved | 1 | 1 | 1 |

The first two changes followed direct observations in the
[follow-up](../conformance-recheck-follow-up/README.md).

* **A41** now covers the scoped Message 22 sender and recipient cases.
  The [six shore scenarios](../../tests/protocol/ais/M13716AisShoreChannelManagement.test)
  verify the accompanying base identity and position, range, recipient
  and stored-region controls, and both resulting transmit channels.
* **T03** now covers the selected TLS negotiation and closure cases.
  The independent peer holds a duplicate transport descriptor open while
  the relay separately records closure by the simulated peer. This
  distinguishes a genuine peer close from test teardown. It does not
  generalize to every certificate policy.

The [P1 review](migration.md#what-the-twelve-priority-tests-establish)
adds **B17** for fragment reassembly and delivery, **J12** for contiguous
JANUS sensing, **V35** for the terrestrial acknowledgment deadline and
**V50** for satellite uplink acknowledgment histories.

The [ranked worklist](priorities.csv) retains all 151 initially partial
requirements. Eight P1 and 58 P2 rows describe material gaps. Another
78 P3 rows cover boundaries, roles or combinations. One row records a
profile decision and six record completed comparisons. The ranking
expresses test priority independently of the force of each clause.

| Remaining P1 requirements | Next observation |
|---|---|
| A20, A24 | Distinguish an advance-known temporary change from persistent migration. Observe both directions of opposite-channel reuse. |
| B13, B14 | Delay actual conveyance after submission and exercise expiry driven solely by a Bundle Age block. |
| V06, V54 | Observe radio use under competing protected receptions and renewed terrestrial assignments across directions. |
| V34 | Count receiver requests independently of sender retransmissions through the limit. |
| J14 | Observe each election at counts 4–7 on air and identify the packet dropped at eight. |

### Profile and source limits

**JANUS.** Keep the packet profile. [The waveform assessment](janus.md)
explains why a transmitter-only trace cannot verify receiver recovery.
J08 is partial for timing. J03, J04, J07, J09 and J16 remain outside
the selected profile, as do ASM coded bits (V01) and overlapping coded
satellite bulletin detection (V64).

**NMEA.** No licensed NMEA 0183 v4.30 sentence definitions were found
in the available standards archives or connected Drive. The
[publisher's page](https://www.nmea.org/nmea-0183.html) describes paid
access. U01 remains unresolved. Fixtures 095 and 096 exercise local VDM
and VDO vectors. Licensed text is needed to adjudicate multipart IDs,
split limits, fill bits and checksums. No purchase was made.

## Execution evidence

The [fixture index](tests.csv) maps numeric IDs to repository paths,
SHA-256 digests, selectors, post-run commands and results. Its comparison
column covers the fixture file itself. A shared helper can also change the
behavior of an unchanged file. A fixture selection can contain multiple
runs. The current native replay includes all ten migration runs. The extended
entry sweep and supplementary checks below are historical results from
the entry follow-up. They were outside this replay.

| Selection | Debug | Release |
|---|---:|---:|
| Current native fixtures | 377/377 | 377/377 |
| Extended entry runs | 64/64 | 64/64 |
| [S01 two-node TLS](../../doc/project/evidence/model/dtn/verify_tcpcl_tls.py) | 8/8 | 8/8 |
| [S02 TLS wire peer](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) | 8/8 | 8/8 |
| [S03 contact refusal](../../tests/protocol/dtn/check-tcpcl-contact-refusal) | 3/3 | 3/3 |

OMNeT++ 6.5.0 loaded the matching debug and release INET libraries from
revision `fc85ff9`. Both ARDORA libraries were rebuilt. Each native path
ran separately through `tests/run-test` with its corresponding `MODE`.
A pass requires exit zero, the named fixture pass, aggregate pass and
zero skips. Each path counts once per mode on the final libraries.

For the extended check, a temporary copy of the unchanged Class A entry
fixture selected seeds 0–31 instead of 0–4, runs 0–63 instead of 0–9
and required 64 successful runs. The sweep includes the original seeds.
