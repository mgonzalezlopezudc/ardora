# ARDORA v0.1.0 standards assessment

For subsequent changes and evidence by source decision, see the
[conformance campaign](../campaign/README.md). The counts below refer to the original review.

**Revisit AIS synchronization before relying on source changes during a
simulation.** In two controlled changes of source priority, the ship kept
transmitting on the old clock phase. The original source selection and
loss fixtures passed. The new cases change the incumbent while a second
qualified station remains silent, a condition those fixtures did not
distinguish.

This assessment applies to [507128a0](https://github.com/mgonzalezlopezudc/ardora/tree/507128a052604237db6014096a8735d7fa98b3e6).
The inventory covers the release. The independent behavioral review covers
eight fixtures and two groups of radio clauses. No simulator code was
changed. The subsequent [9aad1438](https://github.com/mgonzalezlopezudc/ardora/commit/9aad1438)
changes BPv7 fragmentation and its tests. Evaluate B19 separately on that
revision. The AIS and VDES link-layer sources and protocol fixture directories
are identical across these two commits.

[Fresh results](results.csv) agree in release and debug. All eight
original fixtures passed in each build, as did the new ASM comparison.
The AIS diagnostic found the same two phase mismatches in each build.
Fault injection used release mode only. The results table records
fixture selectors, including ranges that stop at the first failure.

## What the coverage numbers mean

The earlier [405-file assessment](../../../../audit/conformance-current/README.md)
classified 170 of 178 selected statements as covered in their profiles.
It left V55 partial, excluded six statements and lacked authoritative
NMEA sentence text for U01. Each statement can combine several obligations.
For example, a receiver can rank two bases correctly on acquisition, lose
an expired base on time and still retain a base that advertises a lower
count. Reporting a single AIS percentage hides this distinction.

The [fixture comparison](fixtures.csv) matches all 405 earlier paths to
the tag. Of these, 114 have identical bytes and 291 changed. Another
40 fixtures bring the release total to 445. Of the 178 historical rows,
164 cite at least one changed fixture. A changed hash calls for review
because a comparison may have changed, even when both builds pass.
Identical hashes leave changes to helpers, settings and production code
unexamined. The two TLS scripts cited by T03 are outside the native count.

| Source | Historical rows | Rows citing changed fixtures | Indexed sections | Sections located from those rows |
|---|---:|---:|---:|---:|
| ITU-R M.2092-2 | 66 | 64 | 344 | 68 |
| ITU-R M.1371-6 | 56 | 51 | 369 | 58 |
| RFC 9171 | 24 | 24 | 67 | 18 |
| RFC 9174 | 13 | 12 | 81 | 17 |
| ANEP-87 Ed. A v2 | 17 | 12 | 59 | 14 |
| ITU-R P.526-16 | 1 | 0 | — | — |
| NMEA 0183 v4.30 | 1 | 1 | — | — |

The [section index](clauses.csv) starts from the five primary documents
identified by [source hashes](sources.csv). Pages count from one in the
PDF or RFC text. Each row represents an indexed heading, including
introductions, parent sections and references. Ranges and table-only
citations have been expanded to their containing sections where possible.
For instance, V56 lists Table 7 with Annex 3 tables, but Table 7 is in
Annex 2 §1.2.7. The [history](history.csv) retains the original locator.
A blank section can have related evidence elsewhere, and one section
can contain many independent requirements. Neither column measures
standards completeness.

The history joins the historical build judgments to the [candidate
reassessment](../../../../audit/reassessment/README.md), [Phase B](../../../../audit/phase-b/README.md)
and [Phase G](../../../../audit/phase-g/README.md) by statement ID. Of 102 reassessed
statements, 53 had direct evidence and 49 carried material qualifications.
The 24 Phase G entries identify follow-up comparisons. In particular,
a rejection test for extension-bearing fragments in v0.1.0 establishes
a profile limit. It does not show successful reassembly.

## AIS source selection

M.1371-6 Annex 2 §3.1.1.3 (PDF p. 20) recommends the eligible base
advertising the largest number of received stations, with the lowest
maritime mobile service identity (MMSI) breaking ties. It separately
requires discontinuing an established base reference when fewer than two
reports remain in the preceding 40 seconds. For a state-3 station with
no base or UTC-direct source, the clause requires synchronization to a
state-2 station. Table 9 (PDF p. 23) explains why checking two state bits
alone misses a change. Both an indirect base reference and a mobile
semaphore, a mobile station used as a clock, produce state 3.

The [diagnostic](AisRanking.test.in) gives two sources different phases
of 2 and 10 ms. Both send two reports before the first source updates
its advertisement at slot 3600, about 96 s. The ship has no direct UTC.
The test requires all scripted receptions, then matches the ship's MAC
reports to decoded radio departures and tests their phase in the open
interval from 101 to 109 s. Both sources still have two recent reports.
The check uses the received frame start, so propagation delay is included.

| Runs | Change at the first source | Reference checked | Result |
|---|---|---|---|
| 0, 4 | No change | First | Aligned |
| 1 | Base count drops from 30 to 10 while the other advertises 20 | Second | Misaligned |
| 5 | Class A source changes from state 2 to 3 while the other remains in state 2 | Second | Misaligned |
| 2, 6 | Same changes, then the second source repeats its advertisement at slot 3675 | Second | Aligned |
| 3, 7 | Repeat runs 1 and 5 with the original phase as the comparison | First | Aligned |

The last pair rules out arbitrary phase drift. The unchanged repeated
announcement is sufficient to move the ship to the preferred source.
Run 1 exposes a departure from the recommended ranking. Run 5 is the
higher-priority finding because a state-2 alternative remains available.
The clause gives no explicit reselection deadline. These observations
establish the transmitted phase during the sampled interval, without
assigning a normative transition time or inferring the ancestry of a
scripted clock.

In [AisMac.cc](https://github.com/mgonzalezlopezudc/ardora/blob/507128a0/src/ardora/linklayer/ais/AisMac.cc#L663-L759),
the receiver compares an incoming challenger with the incumbent, but an
update from the incumbent itself bypasses that comparison. A full search
runs when the current source is cleared. A lower count or a change to
another eligible source class can therefore leave a better candidate
unused. Re-evaluate the eligible peers on a ranking change, applying
only the winner's clock correction. Keep the existing expiry timer,
lower-MMSI ties, UTC precedence and single-hop limit under regression.
Runs 3 and 7 are diagnostic controls for the old behavior and should
cease to align after a correction.

## VDES congestion control

M.2092-2 Annex 3 §5.3 and Table 21 (PDF pp. 51–52) require separate
channel histories over 2,250 slots. A single-slot transmission incurs
one second of quiet below 10% load, two seconds from 10% through 30%
inclusive and three seconds above 30%. A linked chain uses the total
occupied slots and waits after its final block. These constraints
govern when candidate selection may begin. An exact first available
departure also depends on the configured access draw.

A two-message trace on ASM1 and ASM2 only exposes the quiet time after
ASM1. The [third-broadcast probe](channel.py) adds another ASM1 departure
so that the wait after ASM2 becomes observable. It reconstructs both
rolling counts at the second completion. ASM1 holds either 224 or 225
detected slots while ASM2 holds one. The first wait changes from one
second to two, while the second must stay at one in this controlled
schedule. The comparison tolerates alignment to the next slot.

See the [clause review](pilot.md) for the other controls, limits of the
eight fixtures and next comparisons. [Reproduction instructions](reproduce.md)
cover the inventory, both builds and fault injection.

### What the original tests would miss

Two isolated release builds each changed one expression in
[AsmMac.cc](https://github.com/mgonzalezlopezudc/ardora/blob/507128a0/src/ardora/linklayer/vdes/asm/AsmMac.cc#L511-L520).
The first incorrectly assigned exactly 10% load to the lightest tier.
The second always read ASM1's history, even after transmitting on ASM2.

| Release build | QuietTime | LoadWindow | ThirdBroadcast |
|---|---|---|---|
| Unchanged | Passed | Passed | Passed |
| Lower threshold includes 10% | Detected | Detected | Not run |
| Always read ASM1 | Passed | Passed | Detected in run 1 |

The second fault survived both original comparisons. The additional
departure exposed it under the 225-slot load. This identifies a gap
in those two tests. The released code reads the selected channel.

## Next decisions

1. **Correct AIS reselection first.** Preserve the phase comparisons
   as a regression and test the previously selected peer losing priority
   on a tie. Confirm the result at the radio after each change.
2. **Add the third ASM departure to the maintained suite.** Extend the
   experiment with high load on ASM2 and verify both rolling duty budgets
   independently. Keep the 224-slot case as a control.
3. **Continue the standards inventory.** Split ship transmit priority,
   receive protection and late conflicts into separate rows. Review
   VDES A6-4 (V55) with matched terrestrial receivers. For AIS, separate
   mobile source eligibility, transmitted counts and actual relay ancestry.
4. **Review the remaining profiles separately.** Reassess BPv7 on both
   revisions, then TCPCL termination and TLS evidence, JANUS symbol
   boundaries and normative dependencies. Leave NMEA U01 unresolved
   until the licensed sentence definitions can be checked.
