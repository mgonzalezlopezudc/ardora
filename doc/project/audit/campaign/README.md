# ARDORA standards conformance campaign

**Use each result within its stated profile.** A passing AIS test can show
that a particular vessel broadcasts at the expected time. It says little
about another station class, a different access method or the performance
of a physical radio. Start with the [observations](observations.csv) to
find the decision, scenario and comparison behind each verdict.

The [Core replay](qualification-core-37531b93.csv) covers 255 runs in each
build across 19 fixtures on the working tree based on `37531b93`. The
[JANUS review](../../evidence/model/janus/core-review.md) establishes Core for
Band A version 4 baseline coding and contention. The
[DTN review](../../evidence/model/dtn/core-review.md) distinguishes a complete
incoming transfer ID from a truncated prefix. The
[surface review](surface-review.md) traces the 992 previously pending AIS
and VDES decisions. Eleven now have direct observations. The
[source review](source-review.md) narrows the remaining interpretation and
equipment guidance questions.

The [JANUS replay](qualification-janus-window.csv) uses the working tree
based on `025d6d89`. The [access review](../../evidence/model/janus/core-review.md)
distinguishes the exact 3 dB estimator comparison from the two measured
radio inputs on either side of the adaptive threshold.

The [implementation review](../../evidence/conformance/support.md) connects
each feature to production sources and separates proposed checks from
observed behavior. The [Link 4 replay](qualification-vdes-period.csv) at
`025d6d89` checks [incomplete puncturing periods](../../evidence/model/vdes/qualification.md#incomplete-puncturing-periods)
in release and debug for V2E-089 through V2E-091.

The [Link 33 and 34 replay](qualification-vdes-boundary.csv) verifies
V2E-068, V2E-075 and V2E-087 at the [encoder output](../../evidence/model/vdes/qualification.md#why-does-link-34-end-with-data).
Release and debug produced identical results for six inputs on the
working tree based on `b9da3c2a`. The two links share data pattern 4,
but only Link 33 transmits a tail.

The [Table 6 replay](qualification-vdes-tails.csv) verifies V2E-079
through V2E-082 at the encoder output before scrambling. The
[direct comparison](../../evidence/model/vdes/qualification.md#which-termination-patterns-can-be-tested-without-a-radio)
checks 440 vectors across all 22 rows. Both fixtures passed in release
and debug on the working tree based on `b9da3c2a`. The transmission
fixture reproduced the previous bit traces byte for byte.

The [Link 17 short-message replay](qualification-vdes-segment-crc.csv)
verifies V2E-092, V4W-062 and V4W-063 for one packet containing one
or three unsigned segments. The [six cases](../../evidence/model/vdes/qualification.md#where-does-the-crc-go-when-one-message-contains-three-segments)
passed in release and debug on the working tree based on `71a67e5d`.

The [turbo encoder replay](qualification-vdes-turbo.csv) verifies six
mandatory decisions and four definitions in the 12 selected coded modes.
The [branch comparison](../../evidence/model/vdes/qualification.md#how-is-each-encoder-stage-checked)
checks 75,946 constituent clocks before puncturing. Both runs passed
in release and debug on the working tree based on `71a67e5d`. The
previous bit traces matched the Link ID replay byte for byte.

The [Link ID replay](qualification-vdes-header.csv) verifies V2E-036,
V2E-037 and V2E-038 for all 64 inputs. The [header comparison](../../evidence/model/vdes/qualification.md#how-is-each-encoder-stage-checked)
also follows ten IDs to radio departure. Both runs passed in release
and debug on the working tree based on `71a67e5d`. All previous
bit traces matched the Table 4 and 6 replay byte for byte.

The [Table 4 and 6 replay](qualification-vdes-selection.csv) verifies
V2E-065, V2E-066 and V2E-083 for the 12 supported coded links. Both
runs passed in release and debug on the working tree based on `71a67e5d`.
The [encoder comparison](../../evidence/model/vdes/qualification.md#how-is-each-encoder-stage-checked)
checks 127 coded position masks and reverses four unequal Link 28 blocks.

The [ASM encoder replay](qualification-asm-fec.csv) verifies two mandatory
decisions and three definitions in the [selected modes](../../evidence/model/vdes/qualification.md#how-is-each-encoder-stage-checked).
Both runs passed in release and debug with identical bit traces. The
manifest identifies the revised fixture and libraries used in the working
tree based on `71a67e5d`.

The [supporting standards assessment](dependencies.md) checks 16 decisions
across eight editions. It records the distinction between an application
relay and IP forwarding and the limits of the isolated OLSR serializer.

The [previous assessment](qualification-a1d4a9a2.md) verifies five more
mandatory decisions. A late uplink request now triggers a channel check
before the satellite renews a grant. The BPv7 tests compare deterministic
encoding, adapter selection and final refusal. Both TCPCL roles reject
older end certificates. The [selection](qualification-a1d4a9a2.csv)
records 225 runs per build.

The [previous assessment](qualification-3c6d125b.md) verifies five further
mandatory decisions. Two concern BPv7 age and delivery policy. Three
cover satellite fragment boundaries and terrestrial segment headers.
The [selection](qualification-3c6d125b.csv) records the paired runs.

The [previous assessment](qualification-1286fd74.md) verifies 20 further
mandatory decisions. Thirteen previously had partial evidence and seven
were conditional. The [selection](qualification-1286fd74.csv) records the
paired runs, fixtures and library hashes.

The [previous focused assessment](qualification-717ea396.md) adds five verified
mandatory decisions across AIS, VDE-SAT and BPv7. Satellite isolation
requires coordinated training codes. Status reports remain disabled by
default. The opt-in simulation measures how many return opportunities
each burst needs.

The [previous full paired replay](qualification-3dd5a24c.md) covered 221
native fixtures and two TLS drivers. Each build passed 3,850 native runs
and 52 TLS cases. Its [selection](qualification-3dd5a24c.csv) identifies
the earlier fixtures, decisions and build hashes.

The earlier [31 December profile assessment](qualification-2026-12-31.md) replayed
the evidence for all 44 partial mandatory decisions. Each build passed
455 native runs and 22 TLS cases. The report explains why a successful
test can still reproduce a lost satellite transfer and which controls
would distinguish the remaining cases.

The [standards inventory](../../evidence/standard/inventory/README.md)
contains 4,679 draft decisions. All 290 from the
[original assessment](../direct-requirements/assessment.csv) have now
been reconciled. The catalog links 282, including the two BPv7
clock recommendations. The other eight cover aircraft and repeater roles, a carriage definition,
a notation convention and an optional presentation interface.
The [AIS follow-up](ais-follow-up.csv) records a scope and a proposed
check for each of the last 128 entries. Follow the statement ID into
the catalog to distinguish proposed checks from measured behavior.

The [observation ledger](observations.csv) covers 1,002 decisions across
246 native fixtures, two routing drivers and two TLS drivers. Of these decisions, 908 have a verified observation within the stated
scope and 94 have partial evidence. Other decisions may have evidence in
earlier audits or model reports. The [AIS behavioral review](../../evidence/model/ais/behavior.md)
now covers all 120 mapped follow-up entries, with 72 verified and 48 partial.
Eight entries fall outside the station profiles.

The [AIS](../../evidence/model/ais/source-review.md),
[VDES](../../evidence/model/vdes/source-review.md),
[JANUS](../../evidence/model/janus/campaign.md#three-source-questions)
and [DTN](../../evidence/model/dtn/profile-review.md) reviews distinguish
selected interpretations from open source questions. The
[depth declarations](../../evidence/conformance/depth.md) apply to the
seven named profiles.

## Mandatory decisions

The [VDES boundary checks](../../evidence/model/vdes/qualification.md#boundary-checks)
added five verified mandatory decisions after the initial campaign.
[Priority, CRC and withdrawal checks](../../evidence/model/vdes/qualification.md#priority-crc-and-withdrawal)
added eight more. The [access and recovery tests](../../evidence/model/vdes/qualification.md#access-and-recovery)
verified six further decisions, including two under the fractional ASM probability profile.
The [assignment and reuse tests](../../evidence/model/vdes/qualification.md#assignment-and-reuse)
verified seven more by changing the advertised resources, the requesting
vessel or the location of the transmitting ship.
The [access and coverage comparisons](../../evidence/model/vdes/qualification.md#access-and-coverage-comparisons)
verified ten more. The satellite retry experiment also distinguishes
current loss reports from repeated history, leaving V5S-004 partial.
The [timing and signaling tests](../../evidence/model/vdes/qualification.md#timing-and-signaling)
verified six further decisions, including the role-specific interpretation
of the short-data acknowledgment rule in Table 40.
The [ASM access and load tests](../../evidence/model/vdes/qualification.md#asm-access-and-load)
verified five more decisions, including direct measurements of both
access counters and the percentage of occupied slots.
The [candidate selection and busy control tests](../../evidence/model/vdes/qualification.md#candidate-selection-and-busy-control)
verified eight further decisions, including AIS report delivery in a
controlled encounter with a correctly announced reservation.
The [retry exhaustion test](../../evidence/model/vdes/qualification.md#terrestrial-retry-exhaustion)
also verified that a delayed renewal cannot restart the failed uplink
before fresh access. Five more [terrestrial access and session checks](../../evidence/model/vdes/qualification.md#terrestrial-access-and-session-checks)
cover signaling reception, allocation lifetime, frequency stability and
the eligibility of random access slots.
The [ASM and satellite comparisons](../../evidence/model/vdes/qualification.md#asm-retries-and-satellite-transfers)
verified five more decisions. Three further decisions now have verified observations for
[ship-to-ship forwarding](../../evidence/model/vdes/qualification.md#which-ship-receives-a-forwarded-segment),
[coverage handoff](../../evidence/model/vdes/qualification.md#what-changes-at-a-coverage-boundary)
and [ASM slot boundaries](../../evidence/model/vdes/qualification.md#access-rules-that-need-separate-evidence).
A ship can reject competing allocations using distinct training codes
or a bounded arrival delay, but indistinguishable grants still redirect it.
The [signed bulletin comparisons](../../evidence/model/vdes/qualification.md#which-signed-bulletins-change-mobile-access)
verify two more decisions for the terrestrial receiver with a pinned
certificate.
The [transmitter bit comparisons](../../evidence/model/vdes/qualification.md#what-bits-reach-the-transmitter)
verify six more decisions, including the CRC-32 calculation in V2E-097.
The [V.42 citation](../../evidence/model/vdes/qualification.md#which-crc-32-procedure-does-ardora-verify)
remains a separate source question under V2E-112.
Three further decisions cover [satellite ASM and antenna pointing](../../evidence/model/vdes/qualification.md#which-broadcast-can-use-satellite-asm)
and [terrestrial allocation slots](../../evidence/model/vdes/qualification.md#which-signaling-slots-advance-a-session).
The [coordinated grant tests](../../evidence/model/vdes/qualification.md#coordinated-satellite-grants)
verify V5S-036 for two distinct fixed codes. The remaining partial
mandatory VDES decision concerns the final loss report (V5S-004).
The [bitstream comparisons](../../evidence/model/vdes/qualification.md#how-is-each-encoder-stage-checked)
cover the optional transmitter bit model, including paired ASM inputs
and the six-clock order of patterns 8b and 2e.
The [2026-12-30 qualification report](qualification-2026-12-30.md)
connects each protocol change to its control cases. For the next test,
use the [partial evidence checks](partial-checks.csv) alongside the
[unobserved decisions](mandatory-checks.csv). The register includes a
specific next check for every mandatory decision in either group.
The [exclusion review](exclusions.csv) records when each excluded
decision should return to the test plan.

Of the 749 mandatory decisions, **582 have verified observations** and
10 have partial evidence. Another 118 fall outside the current profiles.
The [feasibility review](triage.md) groups all 49 open mandatory decisions by the evidence needed.
The [remaining checks](mandatory-checks.csv) describe the 39 conditional
decisions. Each appears in the exported
register under `next_check`.

The [BPv7 return contact tests](../../evidence/model/dtn/origination.md#reserved-return-capacity)
deliver three reports in three reserved opportunities and four in four.
Shortening either window by one opportunity excludes the deletion
report. BP5-006 remains partial because deployment traffic risk requires
an operator decision.

Of the 29 decisions left pending by the initial catalog review, 15 gained
verified evidence and two gained partial evidence. Eight concern
[AIS satellite control](../../evidence/model/ais/behavior.md) or an
[ASM repeater](../../evidence/model/vdes/mandatory.md). Three depend on
[TCPCL policies](../../evidence/model/dtn/mandatory.md#tcpclv4) that
would allow omitted or unexpected identifiers or reject a keepalive
interval. The fixed peer profile cannot exercise those conditions.

### Earlier review cohorts

The first review covered 296 mandatory decisions awaiting a profile.
The tables below preserve the results at the end of each review.
Use the register for current verdicts.

| Profile | Previously conditional | Verified | Partial | Outside | Still conditional |
|---|---:|---:|---:|---:|---:|
| [AIS](../../evidence/model/ais/behavior.md) | 13 | 6 | 3 | 4 | 0 |
| [JANUS](../../evidence/model/janus/campaign.md) | 6 | 6 | 0 | 0 | 0 |
| [BPv7 and RFC 9758](../../evidence/model/dtn/mandatory.md) | 69 | 47 | 12 | 0 | 10 |
| [TCPCLv4](../../evidence/model/dtn/mandatory.md#tcpclv4) | 76 | 48 | 1 | 0 | 27 |
| [VDES](../../evidence/model/vdes/mandatory.md) | 132 | 33 | 29 | 0 | 70 |
| **Total** | **296** | **140** | **45** | **4** | **107** |

The paired replay covered 48 fixtures supporting these observations and
18 regression fixtures, or 1,084 runs per build mode. The same replay
also checked two AIS transaction definitions and completed the missing
control for I1-011. The table counts only the original mandatory subset.

The following review began with 235 mandatory decisions that already
had catalog links. A link identifies the relevant rule. To record a
verdict, the fixture also had to exercise its trigger and check an
observable result.

| Profile | Reviewed | Verified | Partial | Pending |
|---|---:|---:|---:|---:|
| [AIS](../../evidence/model/ais/behavior.md) | 22 | 15 | 6 | 1 |
| [JANUS](../../evidence/model/janus/campaign.md) | 17 | 16 | 1 | 0 |
| [BPv7, RFC 9758 and RFC 9172](../../evidence/model/dtn/mandatory.md) | 68 | 42 | 17 | 9 |
| [TCPCLv4](../../evidence/model/dtn/mandatory.md#paired-tls-evidence) | 27 | 16 | 3 | 8 |
| [VDES](../../evidence/model/vdes/mandatory.md) | 101 | 50 | 40 | 11 |
| **Total** | **235** | **139** | **67** | **29** |

The 68 supporting fixtures passed in release and debug, with 1,532
selected runs per mode. Sixteen additional regression fixtures passed.
The subsequent replay includes eight paired TLS cases and fourteen
independent peer cases per mode. The [TCPCL qualification report](../../evidence/model/dtn/tcpclv4-qualification.md)
explains the certificate and session checks.

## Decisions requiring interpretation

The [source questions](source-questions.csv) list a specific comparison
or clarification for each of the 20 open cases. For example, RFC 9174
requires reserved bits to be sent as zero and also requires an exact echo
of received segment flags. An ordinary transfer with no unknown flags
cannot distinguish those instructions. Keep TC5-048 open for that input.

The latest review records eleven additional profile interpretations.
[AIS](../../evidence/model/ais/qualification.md) covers AIS4-078 and A7L-098.
[JANUS](../../evidence/model/janus/qualification.md) covers JD-051 and JD-078.
[VDES](../../evidence/model/vdes/qualification.md) covers V2E-040, V2M-018,
V4A-053, V4W-133, V5A-075, V5S-018 and V5W-032. Only V4A-053 also
has a new behavioral verdict among these eleven.

An earlier review recorded the following ten interpretations. The
qualification field keeps the original discrepancy. These choices do
not represent published corrections to the standards.

| Decision | Basis used by the profile |
|---|---|
| I2C-064, I2O-043 | Follow the explicit replenishment inequality in A2-3.3.4.2.1 and count each slot recurrence once as shown in Figure 15. |
| A6-181, A7E-346 | Use Table 40 for the carrier-sense timing markers and Table 42 for permission to originate Message 12. |
| A7L-227, A7L-283 | Use byte-aligned Message 26 capacities and preserve the reserved orientation range in Table 84. |
| J2-034, J2-053 | Compare the printed data example after the flush output and use the zero-based tone pairs in Table II. |
| V4A-018, V4A-173 | Follow the explicit monitoring channel assignments and the mobile Message 92 access requirement in A4-4.22. The shore return path remains a separate question. |

The review of 798 previously undecided profile entries moved five to
the GMSK catalog, classified 462 as conditional and 329 as outside scope,
and left two external-reference decisions open. Conditions select the
role or configuration to test. Exclusions should be reconsidered when
the supported equipment or service changes.

## Implementation and verification plan

Each phase has a reproducible result and a boundary for the next review.
The model reports give the commands, scenarios, expected observations
and limitations. Results were collected in successive development builds
using OMNeT++ 6.5.0 and INET 4.8.0. Read the
[release assessment](../conformance-v0.1.0/README.md) separately when
evaluating that published version.

| Phase | Result | Next acceptance check |
|---|---|---|
| 1. Consolidate AIS corrections | [Priority, silence, UTC, synchronization and garbled slots](../../evidence/model/ais/results.md) have separate regression cases. | Keep these cases passing as further access modes are enabled. |
| 2. Absolute timing | [AIS measurements](../../evidence/model/ais/campaign.md) compare radio events against a shifted UTC grid with 104 µs mobile and 52 µs base limits. | Vary the vessel’s own UTC availability independently of the shore source. |
| 3. Channel access | Entry selection, countdowns and replacement offsets are checked at the radio and peer. | Exercise random-access probability boundaries and collisions with outstanding allocations on both channels. |
| 4. Reporting and messages | The AIS report lists Messages 1–27. Speed tests cover Class A, Class B SO and Class B CS. | Separate transmission from reception for each role. Cross polling, assigned operation and silence with queued reports. |
| 5. Packet radio | Tests cover stuffed payload limits, failed checksums, power commands, channel changes and sampled GMSK modulation. | Check the remaining packet timing and switching combinations. Keep waveform, antenna and equipment tests separate. |
| 6. BPv7 and TCPCLv4 | The [DTN report](../../evidence/model/dtn/campaign.md) covers the original 52 decisions. Later checks cover [BPSec origination](../../evidence/model/dtn/origination.md) and [mutual TLS](../../evidence/model/dtn/mandatory.md#paired-tls-evidence). | Exercise opaque record transfer across a simulated link, then qualify optional transport and security profiles individually. |
| 7. JANUS | [Core checks](../../evidence/model/janus/core-review.md) cover baseline coding and contention in Band A version 4. | Assess prohibitions and faults for Edge, then measure later adaptive tracking under changing noise. |
| 8. VDES | [Footprint, allocation and sharing tests](../../evidence/model/vdes/campaign.md) distinguish power-mask compliance from delivery. The [paired sensitivity analysis](../../evidence/model/vdes/sharing-sensitivity.md) explains why V55 remains partial. | Repeat across traffic loads and receiver margins. At 3.125 W the two weakest links each lost 16 of 192 messages. |
| 9. Reconcile inventory | All 920 primary headings have draft entries. The [mapping gaps](../../evidence/standard/inventory/mapping-gaps.csv) distinguish source questions from decisions awaiting a profile. | Resolve the 20 source questions and identify the external guidance needed for I1-005 and V1-022. Qualify 1,424 conditional entries by configuration. |
| 10. Maintain traceability | Public checks validate each observation and CI exports a per-decision register. Private checks verify archive pins, locators and generated mappings. | Repeat native measurements after relevant changes, retain the two build records and review the scope before updating a verdict. |

## Read a decision

For example, follow I2D-024 through M13716-SYNC to the
[Class A source selection test](../../../../tests/protocol/ais/M13716AisSynchronizationSourceSelection.test).
In case 18 the ship has no direct UTC. Its transmitted reports follow a
shore clock, switch to an indirect UTC source and return to the shore
clock. The reported state and the slot phase verify fallback in that
configuration. Losing an onboard UTC source during operation would
exercise a different transition.

A row marked `verified` records the comparison in its scope. A `partial`
row identifies limited evidence or an observed shortfall. A `failed`
row records a violated expectation. The `related_checks` column lists
procedures associated with the feature, while `observations` identifies
the specific procedure, fixture, runs and scope used for a verdict. A
decision without a campaign observation retains its applicability or
review status. Historical evidence remains available in separate columns.
Several decisions may share a test and one decision may have several
observations. These totals cannot measure overall compliance.

## Reproduce and maintain the register

Run the following from the repository root. The first two commands use
public files alone. The third requires the [local archive](../../evidence/standard/archive.md).

```bash
make check-project
python3 doc/project/enforcement/campaign.py --export decisions.csv --conditional profiles.csv
make check-standards
```

Use `profiles.csv` to select the next configuration. Its 121 rows group
the 1,424 conditional decisions by source and applicability rationale,
starting with the groups containing the most mandatory decisions. The
39 mandatory entries apply only when their conditions hold. For example,
the first group contains 16 mandatory VDES decisions among 71 entries. Look up each ID in `decisions.csv` to match station role,
channel and session before selecting stimuli. A shared rationale can span
several configurations, so a single run may cover only part of a group.

The routing drivers require the INET AODV feature. The raw OLSR driver
uses curl to fetch the pinned INETMANET sources from GitHub and builds
them under `out/`. Driver selections count configurations in script order,
each using run zero. The public evidence checks need no download of
INETMANET sources.

The TLS drivers use OpenSSL and `uv` with the Python `cryptography`
package. The runner allows 60 seconds for the simulator to load and
open the independent peer connection. This allowance ends before the
first contact exchange. With both modes built and the simulation
environment active, choose a new output directory. The [campaign runner](../../enforcement/campaign.py)
executes each distinct fixture once per mode, including all 432 V55 runs.
It checks the reported fixture set and writes separate logs and CSV files
with SHA-256 digests of the test files and loaded project library. Keep the
revision and local diff alongside these files to identify included helpers
and configuration. A successful replay records fixture outcomes. Review
the assertions and any measured losses before changing a decision.

```bash
python3 doc/project/enforcement/campaign.py --replay out/ardora-native-results --jobs 2
```

When adding a result, update the source link and applicability queue
together, then trace the statement through its feature, procedure and
[fixture selection](../check-fixtures.csv). Record the measurement in the
model report and add the decision IDs and scope to the observations table.
Use the ledger selection in the selection column and name any narrower
cases in the scope. For a sweep, specify the run range in `%extraargs`
and check the expected run count. Remove a mandatory decision from
[remaining checks](mandatory-checks.csv) when its first observation
is recorded. Refresh generated tables as described in the inventory.


The [input manifest](inputs.sha256) identifies fixture versions and
local test headers, shared NED fixtures, external Python result checks,
TLS drivers and their supporting files. Public checks detect a changed assertion
even when the fixture name and selected runs remain unchanged. After
rerunning affected tests and reviewing their scope, refresh it with
`python3 doc/project/enforcement/campaign.py --fingerprints > doc/project/audit/campaign/inputs.sha256`.
This manifest tracks the tests. The native logs identify the build.
