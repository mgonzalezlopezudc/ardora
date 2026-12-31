# Standards requirements inventory

Use this inventory to find a rule in a source document and see which
other conditions, exceptions or alternatives deserve review. Start with
[sections.csv](sections.csv) for a clause, [objects.csv](objects.csv) for
a table or figure, or the [edition index](../index.md) for requirement decisions.

**Inventory scope.** All 920 indexed headings in the five primary editions
have draft entries. There are 4,617 decisions for those editions and 62
for selected supporting clauses. Of these, 20 flag unresolved questions.
A heading can group many obligations or contain only a diagram, example
or bibliography. Each decision records one interpretation, which can
still group related fields. See the [campaign](../../../audit/campaign/README.md) for subsequent
review, applicability decisions and observations against code and tests.
Do not use the row count as a conformance percentage.

| Primary source | Indexed headings | Tables | Figures | Selected ARDORA statements |
|---|---:|---:|---:|---|
| AIS, ITU-R M.1371-6 | 369 | 89 | 42 | [AIS catalog](../itu/r-m1371-6/catalog.md) |
| VDES, ITU-R M.2092-2 | 344 | 91 | 65 | [VDES catalog](../itu/r-m2092-2/catalog.md) |
| BPv7, RFC 9171 | 67 | 7 | 2 | [BPv7 catalog](../rfc/rfc9171/catalog.md) |
| TCPCLv4, RFC 9174 | 81 | 20 | 28 | [TCPCL catalog](../rfc/rfc9174/catalog.md) |
| JANUS, ANEP-87 Edition A Version 2 | 59 | 44 | 3 | [JANUS catalog](../nato/anep-87-a-v2/catalog.md) |

Fourteen supporting editions have targeted entries. The [dependency assessment](../../../audit/campaign/dependencies.md) covers eight of them. The
[shipboard priority rules](../imo/msc-593-111/requirements/msc593-priority.csv) distinguish
terrestrial and satellite VDE, while [Appendix 18](../itu/radio-regulations-2024-volume-2/requirements/rr18-channels.csv)
identifies the radio channels. For BPv7, read the
[security block rules](../rfc/rfc9172/requirements/rfc9172-blocks.csv) alongside the
[default contexts](../rfc/rfc9173/requirements/rfc9173-context.csv). The latter includes
three informative examples. The
[security reason codes](../rfc/rfc9172/requirements/rfc9172-reasons.csv) account for the
gap between 11 and 17 in RFC 9171 Table 1. The
[administrative record update](../rfc/rfc9713/requirements/rfc9713-records.csv) changes
how the receiver identifies valid record types, and the
[ipn update](../rfc/rfc9758/requirements/rfc9758-encoding.csv) adds an alternative endpoint
encoding. Consult both the original and the applicable update.

## Follow one AIS rule into the evidence

When a ship lacks direct and indirect UTC, how should it choose between
base stations? [I2D-011](../itu/r-m1371-6/requirements/ais-a2-mac-dls.csv) records the
recommendation in A2-3.1.1.3, PDF page 20. Consider stations heard at
least twice in the last 40 seconds and prefer the one reporting the most
received stations. The next row, I2D-012, records a mandatory action when
the selected base falls below that threshold. Keeping these cases separate
makes it possible to review selection and loss independently.

1. [Catalog links](catalog-links.csv) associate both decisions with
   [M13716-SYNC](../itu/r-m1371-6/catalog.md). That statement summarizes
   several source rules, including both recommendations and obligations.
2. The [AIS feature map](../../protocol/ais/features.md) assigns
   M13716-SYNC to AIS-F-AUTONOMOUS and AIS-F-SHORE. The
   [statement and feature pairs](../../../audit/statement-features.csv)
   preserve those assignments.
3. For the autonomous feature, [AIS-C-SYNC](../../protocol/ais/checks.md)
   describes the stimulus and observable clock phase. The
   [coverage ledger](../../model/ais/coverage.md) names the fixtures and
   runs, also recorded in [check-fixtures.csv](../../../audit/check-fixtures.csv).
4. Read the [results](../../model/ais/results.md) for the revision, build
   and runs actually reported. The [v0.1.0 assessment](../../../audit/conformance-v0.1.0/README.md)
   records separate observations on a pinned revision. A catalog link alone
   cannot show which branch a test exercised or establish a pass.

The [project requirements](../../../requirement/scope.md) describe what
ARDORA sets out to provide. [Claim coverage](../../claim-coverage.md)
connects those goals to selected observations across models.

## Read and extend a decision

Use the filename prefix to select an edition in [sources.csv](sources.csv).
Keep the ID stable when correcting a locator. Record the processor's clause
label and one-based physical PDF page, then identify the paragraph, field,
note or figure in the locator. Printed page numbers can differ. For example,
VDES labels two tables 42, one on PDF page 83 and one on page 90. The
section and page distinguish the two.

Read role and trigger together before applying the behavior. Qualifications
carry exceptions, limits or alternatives. Dependencies point to other
clauses and publications. The domain describes the subject of the rule.
A radio requirement may need a waveform model, while a protocol rule may
be observable at a packet boundary. Neither assignment settles whether a
particular ARDORA model claims that behavior.

| Force | Interpretation |
|---|---|
| mandatory | Obligation or prohibition under the stated conditions |
| recommended | Preferred behavior, including advice against an action |
| permitted | Optional behavior or allowed alternative |
| definition | Format, value, calculation, state or procedural meaning |
| informative | Context, example, navigation or provenance |
| unresolved | Conflicting or incomplete source information requiring review |

For the RFCs, apply BCP 14 keyword force only to uppercase uses. Consult
the locator for lower-case guidance and explicit prose definitions. A
definition can constrain interoperability even without a modal verb.

## Review status

The independent spot checks covered VDES Annex 6, BPv7 §§4.4 and 5,
TCPCL §§5.2.3–5.2.4 and JANUS physical pages 17–28 and Annexes B, C
and E. They led to changes in the station roles for AIS priority, the
handling of TCPCL refusals, the conditions for BPv7 expiration reasons
and the interpretation of JANUS reservation timing. In particular,
all 256 JANUS version 4 interval entries agree with their formulas in
seconds, even though Annex C prints an inconsistent day conversion for
code 10. See [J2-123](../nato/anep-87-a-v2/requirements/janus-baseline.csv).

## What the mappings cover

All 85 selected statements have draft source links. The 2,218
[associations](catalog-links.csv) involve 2,152 distinct decisions because
some decisions contribute to several statements. A link identifies a
relevant passage. Individual fields, exceptions and model applicability
still need review.

The [catalog coverage table](catalog-coverage.csv) follows each of the 97
statement and feature pairs. Decision counts include the informative
subset and repeat when a statement has several features. Checks and
distinct fixture paths belong to the feature as a whole. For example,
AIS-C-REUSE shares a feature with AIS-C-SYNC, so both appear beside
M13716-SYNC. Use the procedure and assertions to determine which
synchronization conditions a fixture actually exercises.

The [DTN ledger](../../model/dtn/coverage.md) illustrates the difference
between a fixture and complete evidence. BP-C-REGISTRY now exercises
administrative delivery. BP-C-BPSEC still carries an open item alongside
the protected CRC and origination checks. The table excludes the `Open` marker from counts.

The [mapping gaps](mapping-gaps.csv) group the remaining 2,527 decisions
by source and clause. The 2,148 entries in `unmapped` have a draft scope assessment below. Another
359 entries provide background and 20 require source clarification.
These counts cover only clauses with draft decisions. Consult
[sections.csv](sections.csv) for pending material in supporting documents.

## Which unlinked decisions apply?

The [applicability review](applicability.csv) groups decision IDs by
protocol, scope judgment and reason. Search for a whole ID, then read the
role, trigger, force and qualifications in its original decision. The
judgments describe the profiles linked below. They are a first pass by
topic, subject to individual review. A new profile can change a judgment.

| Protocol profile | Applicable | Conditional | Outside | Review | Total |
|---|---:|---:|---:|---:|---:|
| [Terrestrial AIS](../../protocol/ais/standards.md) | 0 | 541 | 509 | 1 | 1,051 |
| [VDES](../../protocol/vdes/standards.md) | 0 | 643 | 145 | 1 | 789 |
| [BPv7 and TCPCL](../../protocol/bpv7/features.md) | 0 | 190 | 62 | 0 | 252 |
| [JANUS](../../protocol/janus/standards.md) | 0 | 53 | 3 | 0 | 56 |
| **Total** | **0** | **1,427** | **719** | **2** | **2,148** |

- **Applicable** identifies behavior in the selected profile. Start by
  comparing the decision with the catalog wording and a peer observation.
- **Conditional** needs a specific service, role or configuration. For
  example, select the VDES link and burst type before evaluating its coding.
  Every remaining VDES candidate depends on a selection or needs review,
  apart from the equipment exclusions. The table omits already linked rules.
- **Outside** identifies a boundary of the current claim. For example,
  the JANUS symbol model records frequency slots. Assess chip envelope
  shaping separately with the offline waveform receiver.
- **Review** leaves two external references open. I1-005 depends on the
  applicable IALA guidance. V1-022 requires identifying the relevant IMO,
  IEC and IALA publications for the intended VDES equipment.

The [original direct assessment](../../../audit/direct-requirements/README.md)
contains 290 decisions. Of these, 282 now have a catalog link, including
the two [clock recommendations](../../model/dtn/origination.md#local-clock-accuracy).
Eight AIS equipment, repeater, notation or interface items
fall outside the selected profiles. The [AIS follow-up](../../../audit/campaign/ais-follow-up.csv)
gives the scope and next check for each of the last 128 decisions.
The zero in the applicable column means the mapping queue is empty.
It says nothing about whether the implementation passed those checks.

For a worked example, the [JANUS baseline assessment](../../model/janus/baseline-assessment.md)
compares encoder decisions with the implementation and one executed vector.
An applicable decision can have evidence even while the catalog association
remains open. When a reviewed association enters [catalog links](catalog-links.csv),
remove the ID from the applicability queue in the same edit. Preserve the
scope and conditions in the corresponding statement or profile. Both public
and archive checks require each remaining candidate exactly once.

## Check for omissions

- [Sections](sections.csv) marks a clause as draft once it has an entry.
  Inspect unindexed spans and headings with zero cues as well. A clause
  may have several spans around page furniture.
- [Objects](objects.csv) uses the AIS and JANUS indexes and the VDES and
  RFC captions. Nearby IDs share the clause and page. Inspect the original
  graphic, continuation pages and footnotes before claiming that every
  field or transition has been considered.
- [Search cues](cues.csv) preserves keyword case and character offsets in
  the processed text. A cue can fall in both a table and its enclosing
  clause. Each source offset appears once. The list includes ordinary uses
  of words such as “may” and omits obligations expressed solely by numbers.
- [References](references.csv) lists candidate mentions, including self
  references and historical editions. [Normative references](normative.csv)
  separately follows RFC 9171 §10.1 and RFC 9174 §9.1. Four of their 27
  entries point to indexed documents. “Unindexed” means outside this
  archive index. It says nothing about availability elsewhere.
- The [archive](../archive.md) also pins supporting material. The campaign
  uses the Appendix 18 index. A separate [full-volume index](../itu/radio-regulations-2024-volume-2/sources.csv)
  supports broader searches. Check edition-specific
  dependencies before applying a newer text. The [AIS profile](../../protocol/ais/standards.md)
  records the gaps for ISO/IEC 13239 and NMEA 0183. Review of external
  requirements and transitive references remains open.

## Reproduce the checks

From the repository root, run `make check-project` for the public evidence
and link checks. With the [local standards archive](../archive.md) installed,
run the following to validate source pins, span digests, decision locators
and generated tables.

```bash
python3 doc/project/enforcement/check_inventory.py
```

After reviewing a deliberate change to the decisions, run the same command
with `--write` to refresh location and mapping tables. It leaves the decisions and
catalog links untouched. Review the diff before accepting new counts or
lost IDs. To inspect full source spans locally, use `--local-text` with
a new private file outside the repository. Keep source extracts local.
