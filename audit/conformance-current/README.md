# ARDORA conformance verification

The [high-priority follow-up](p1.md) found missed Class A reservations when a ship returns to high speed. The entry results below cover the earlier revision.

**The Class A entry discrepancy is resolved.** Runs 3 and 9 now satisfy
the same two-channel check that exposed the failure. Both reporting rates
also passed an extended sweep of seeds 0–31 in debug and release.

This report covers [revision ce58383e](https://github.com/mgonzalezlopezudc/ardora/commit/ce58383e2c67620b22c5105561f6db48b2fbddbc).
It updates the [independent review](../conformance-recheck/README.md)
and [13-finding follow-up](../conformance-recheck-follow-up/README.md)
with a targeted review of changed evidence and a full regression replay.
The earlier assertion groups and their line numbers belong to their
original snapshots. The production investigation was separate from the
original black-box review.

## What changed on air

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

The migration controls are specific to their seed. The two-channel
comparison constrains the observed slot geometry and cannot establish
the distribution of random choices. A17 therefore remains partial.

## Coverage and priorities

The [requirements ledger](requirements.csv) retains all 177 original
IDs, including exclusions. Both modes have the same classifications.

| Coverage | Previous | Current |
|---|---:|---:|
| Covered within scope | 18 | 20 |
| Partially covered | 151 | 149 |
| Outside the selected profile | 7 | 7 |
| Unresolved | 1 | 1 |

Two changes follow from new direct observations in the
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

The [ranked worklist](priorities.csv) includes one disposition per
previously partial ID. **12 P1** and **58 P2** rows describe material
gaps where an incorrect transmission, delivery or state transition could
escape detection. **78 P3** rows extend observed behavior to additional
boundaries, roles or combinations. One row records a profile decision
and two record the completed comparisons. The ranking is a proposed
test order, independent of the normative force of each clause.

Start with these four groups. Each uses one observable event history to
distinguish several plausible failures.

| Order | Requirements | First experiment |
|---|---|---|
| 1 | A20, A24, V06, V54 | Move competing reservations across the edges of a multi-slot transmission and observe actual use of both channels through migration. |
| 2 | B13, B14, B17 | Hold and reorder fragments across a contact. Compare age, expiration and exact delivery when the final gap closes. |
| 3 | V34, V35, V50 | Lose distinct fragments in adjacent frames and compare per-session loss masks and sender recovery with the independently received bursts. |
| 4 | J12, J14 | Move the last busy sample across a sensing boundary and distinguish repeated busy windows in one slot from separate busy slots. |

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
runs. The parameter sweep and supplementary scripts are counted separately.

| Selection | Debug | Release |
|---|---:|---:|
| Native fixtures | 377/377 | 377/377 |
| Extended entry runs | 64/64 | 64/64 |
| [S01 two-node TLS](../../doc/project/evidence/model/dtn/verify_tcpcl_tls.py) | 8/8 | 8/8 |
| [S02 TLS wire peer](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) | 8/8 | 8/8 |
| [S03 contact refusal](../../tests/protocol/dtn/check-tcpcl-contact-refusal) | 3/3 | 3/3 |

OMNeT++ 6.5.0 loaded the matching debug and release INET libraries from
revision `fc85ff9`. Both ARDORA libraries were rebuilt. Each native path
ran separately through `tests/run-test` with its corresponding `MODE`.
A pass requires exit zero, the named fixture pass, aggregate pass and
zero skips. The debug runner was interrupted after 267 unique selections.
The remaining 110 paths were resumed on the same binaries. Repeated
selections count once per path and mode.

For the extended check, a temporary copy of the unchanged Class A entry
fixture selected seeds 0–31 instead of 0–4, runs 0–63 instead of 0–9
and required 64 successful runs. The sweep includes the original seeds.
