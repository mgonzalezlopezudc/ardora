# ARDORA standards and index review

22 December 2026 · ARDORA `52eea6cc747d` · Shared processor `6ceb9a2`

The archive has expanded since this review. Check the
[current edition index](../../doc/project/evidence/standard/index.md)
before requesting any of the sources listed as missing below.

**Use ANEP-87 Edition A Version 2 as the sole active JANUS document.** The most important missing sources for the current checks are the IPN and CBOR specifications, the propagation references and the IMO ship priority profile. The eight installed ARDORA indexes reproduce from the archived PDFs. Their coverage and extraction limitations differ.

This review compared the [364-test inventory](tests.csv), test fixtures and notes, project evidence, manuals and plans with the local archives. It did not inspect ARDORA implementation source, run simulations or regrade each test. “Missing” refers to the project archives and shared RFC collection. It says nothing about availability from a publisher. Pages below count physical PDF pages unless labeled printed.

## JANUS edition decision

The NATO promulgation letter of 27 February 2024 on PDF page 3 supersedes Edition A Version 1 and directs disposal under local procedures. The [publication catalog](https://www.intertekinform.com/en-gb/standards/nato-anep-87-ed-a-ver-2-2024-737592_saig_nato_nato_3378714/) also identifies Version 2 as current. Keep the 2017 source digest, historical citations, toolkit revision and [reference vectors](../../tests/protocol/janus/reference-vectors.json) for provenance. There is no need to acquire or index Version 1 for current conformance work.

| Question | Evidence and consequence |
|---|---|
| Which packet format is current? | Version 2 Table I, p. 17, assigns packet version 4. Annexes B and C give its schedule tables. A test that rejects 4 can check a restricted version 3 profile only. |
| Can we check older packets? | Table I footnotes and Annex E, p. 107, retain packet version 3 timing. Reservation index 84 means 10 s for version 3 and 100.16 s for version 4. Test the same field under both version numbers if legacy compatibility is claimed. This does not imply a requirement to accept both versions. |
| What does the old publication add? | The [historical reproduction procedure](../../tests/protocol/janus/baseline-format.md) checks the 2017 file hash and 256 printed values on pp. 33 and 35. The current document cannot reproduce that particular comparison. Its Annex E gives formulas. |
| Does the distinction affect the audit? | Yes. Evaluate the historical version 3 tests against their declared profile. Classify missing version 4 evidence separately. The [digest comparison](check_intervals.py) still yields `4645026e` via nanoseconds and `d9f85b83` with direct 10 ns rounding, versus `ea698cb7` in the fixture. The mismatch alone cannot identify an incorrect entry. Compare per-index values and rounding before changing expectations. |

The [JANUS source record](../../doc/project/evidence/protocol/janus/standards.md) now points to the [2024 catalog](../../doc/project/evidence/standard/nato/anep-87-a-v2/catalog.md). The [edition review](../../doc/project/evidence/model/janus/edition-comparison.md) distinguishes those requirements from the [2017 record](../../doc/project/evidence/standard/nato/anep-87-a-v1/catalog.md). The [independent interval check](check_janus_v4.py) matches all 256 version 4 seconds values. Annex E only establishes the stated compatibility rules.

## What the archive can answer

| Lookup | Source | Indexed PDF pages | Verified coverage |
|---|---|---:|---|
| ais | ITU-R M.1371-6 | 156 | All clause and table identifiers in the [AIS catalog](../../doc/project/evidence/standard/itu/r-m1371-6/catalog.md) resolve. 369 clause, 89 table and 42 figure records. |
| ais5 | ITU-R M.1371-5 | 148 | A2-4.4.1 on pp. 57–60 covers intentional reuse. Use dated references and record profile choices. |
| channels | ITU-R M.1084-5 | 14 | Annex 4 on pp. 11–14 covers channel designators. |
| rr18 | Radio Regulations 2024, Volume 2 | 332–337 | All six pages of Appendix 18. The partial status is intentional. The remaining 805 pages are outside the index. |
| vdes | ITU-R M.2092-2 | 159 | All six annexes. The [VDES catalog](../../doc/project/evidence/standard/itu/r-m2092-2/catalog.md) clause locators resolve. Tables 7, 8, 18, 20, 21 and 27–33 and Figures 27–28 start within the cited printed page ranges. |
| janus | NATO ANEP-87 A v2 | 108 | 59 clause, 44 table and 3 figure records. All 124 extracted links resolve. |
| bpv7 | RFC 9171 | 53 | All 26 distinct section or appendix URL anchors found in test notes, evidence and plans resolve. |
| tcpcl | RFC 9174 | 62 | All 12 distinct anchors checked by the same method resolve. |

The [VDES source record](../../doc/project/evidence/protocol/vdes/standards.md) selects M.1371-5 for reuse. M.2092-2 A3-4.3.6 leaves the edition unspecified. A3-1 names M.1371-5 Annex 7 for optional carrier sensing. A4-4.5 points to M.1371-5 Annex 1 for §3.3.7, which is actually in Annex 2, pp. 46–47.

### Limits of the indexes

- Only AIS M.1371-6 and JANUS have separate table, figure and reference lookups. The other six profiles use bookmark headings and searchable layout text. Check the original PDF for diagrams, formulas and column alignment.
- M.1371-6 has 494 resolved and nine unresolved links. Two are external. The remaining seven occurrences are on pp. 53, 55, 100, 111, 135, 154 and 156. The printed references exist, but matching canonical identifiers are absent. Do not silently redirect them.
- Private-use characters remain in M.1371-5 on pp. 34, 50, 60–61, 112, 130 and 133, including mathematical operators. M.2092-2 has them on pp. 19 and 114. M.1084-5 has one in the copyright line on p. 2. Use the original pages for numerical decisions. The older auxiliary `processed/ais` text is separate from the canonical M.1371-6 corpus.
- Eight short-heading warnings in the six bookmark indexes correspond to parents with subsections. Use `get clause LABEL --children --json` to enumerate immediate children.

## Missing or unindexed sources

| Priority and source | Local evidence and action |
|---|---|
| Current tests · RFC 9758 and RFC 8949 | Missing. Needed for [IPN address vectors](../../tests/unit/BundleEncoding_1.test#L184) and CBOR encoding decisions. RFC 9171 alone cannot supply the subsequent IPN update. |
| Current tests · ITU-R P.526-16 | Missing. The [diffraction fixture](../../tests/unit/SphericalEarthDiffractionPathLoss_1.test) refers to Annex 1 §§3.1.1 and 3.2. The independent Python calculation is available. |
| Model validation · ITU-R P.525-5, P.527-6, P.834-9 and 1996 Earth-Space Propagation Handbook §8.2.1.1 | Missing. The [validation plan](../../plan/done/ais-maritime-validation.md#L54) identifies free-space loss, surface properties, effective radius and reflection. |
| Ship equipment priority · IMO MSC.593(111) annex §2.1.3 | Missing. Needed for the selected TER versus SAT ordering in the VDES profile. |
| AIS framing · RFC 1662 Appendix C and ISO/IEC 13239:2002 | RFC 1662 is available as `ardora-standards/source/ietf/rfc1662.txt` only. ISO/IEC text is missing. The RFC supplies an independent FCS method. It cannot establish full HDLC coverage. |
| Network tests · RFC 791 §3.2 and RFC 768 | Missing. The [acoustic fragmentation notes](../../tests/protocol/acoustic/aloha.md) explicitly use RFC 791. Prioritize UDP rules where the tests make transport-level claims. |
| DTN reporting and security · RFC 9713, 9172 and 9173 | Missing. Include the administrative registry update and the project’s separate BPSec qualification evidence. Keep these separate from what the 364 tests exercise. RFC 9171 errata 7337, 8043 and 8525 are cited in the project records and need a separate check against publisher dispositions. |
| Interface claims · NMEA 0183, IEC 61162 and IEEE 754 | No edition-specific primary texts found. Keep sentence and numeric fixture claims limited to the tested representation. |
| Related evidence and future work | RFCs 1122, 3561, 3626, 4838, 6693 and 8259, ITU-R Report M.2435-0, IEEE 802.15.7-2018, CCSDS 734.3-B-1 and 734.20-O-1 are absent. These are supporting or conditional sources. A citation in a plan does not establish a conformance claim. |

## Verification record

For each ARDORA corpus, source hashes and recorded artifact hashes matched, SQLite integrity passed, and the expected physical page files were present. All 1,385 node IDs matched between SQLite and structural records. All 1,715 text spans matched their recorded hashes. No missing parent or full-text search row was found. All eight indexes were rebuilt separately in scratch space. Extracted documents and structural records matched byte for byte. One live lookup per key also succeeded. These checks do not prove semantic completeness or the accuracy of every table cell.

The four shared INET corpora cover ten PDFs. Both ETSI documents, three FlexRay documents, four IEEE documents and ISO 11898-1:2024 passed source, freshness, page, node, text-span and SQLite checks. The older IEEE, ISO and FlexRay manifests lack per-artifact checksums. Of 24 INET PDFs, 14 are outside these indexes, including six other ETSI specifications, five other IEEE editions or amendments, Bosch CAN and two NXP data sheets. None supplies the missing ARDORA editions above. The shared RFC collection also contains plain texts for RFCs 8446, 9147, 9846 and 9853. They are outside the structural indexes.
