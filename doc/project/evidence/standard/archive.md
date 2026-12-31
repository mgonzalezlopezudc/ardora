# Check the local standards archive

Run `make check-standards` from ARDORA with the live `ardora-standards` skill and its shared processor installed. The default archive is the sibling `ardora-standards` directory. For another checkout set `ARDORA_STANDARDS_ROOT` to the archive and `ARDORA_STANDARDS_PROCESSOR` to the processor executable. The check is offline and read-only. It verifies source digests, index freshness, page selection, database integrity and one clause per indexed source. Use `make check-project` for the public Markdown, fixture and evidence ID checks without the archive.

For example, run `.agents/skills/ardora-standards/scripts/lookup msc593 get clause 2` and inspect paragraph 2.1 item .3. Only AIS M.1371-6 and JANUS have reference graphs. RFC 1662 and the AIS contents page are supporting files. ISO/IEC 13239 is licensed and unavailable here. ANEP-87 A v1 is historical. These checks cover the listed sources and cannot establish completeness or conformance.

The check submits all sample clauses to `lookup check-clauses` in one batch. If an older helper or processor reports an unsupported command, the check runs the same lookups individually. It prints the source list only after the entire archive passes.

## Evidence links

The [requirements inventory](inventory/README.md) indexes the five primary
standards and shows how a source decision relates to a selected catalog
statement. Use the [catalog links](inventory/catalog-links.csv) to trace
individual decisions, [catalog coverage](inventory/catalog-coverage.csv)
to find related checks and [mapping gaps](inventory/mapping-gaps.csv)
to locate decisions that still lack an association.

The [statement and feature inventory](../../audit/statement-features.csv) records the reviewed catalog assignments. The [check and fixture inventory](../../audit/check-fixtures.csv) records each selected fixture path and run selection, including checks marked open. A fixture can support several checks. Count its runs once per fixture and selection when reporting execution totals.

When changing coverage, verify the affected clause and fixture assertions, then update the corresponding inventory rows alongside the Markdown. The inventories preserve the reviewed associations across edits. Regenerating them automatically from the edited ledgers would hide accidental omissions.

Each protocol check names its applicable features. The coverage ledger must preserve these pairs. The fixture maps use zero-based run numbers, except that JANUS reports counts per build mode. The checker reads the single independent parameter sweep and any explicit run range in each mapped fixture. Parallel parameters follow that sweep. Extend the checker before mapping more complex configurations. Passing these checks establishes internal consistency. Inspect fixture assertions separately to judge what the run proves.

## Source pins

Pages count from the start of each file, including front matter. RFCs 791, 1122, 3561, 3626 and 8259 use the original RFC Editor text with form-feed page breaks. Only the Radio Regulations use a partial selection, Appendix 18 on pages 332–337 of 811.

| Lookup | Source file | Pages | Sample clause | SHA-256 |
| --- | --- | --- | --- | --- |
| ais | itu-r-m1371-6.pdf | 156 | A6-4.3.1.2 | `126025db40f545454bbfc192c85353bd24bded48016f853ec184ef46f704a1dd` |
| ais5 | itu-r-m1371-5.pdf | 148 | A2-3.3.7 | `51227da7b51e94d301ebfce8c2cd94f3b1e00763f803fa13c7e9ade86126550c` |
| channels | itu-r-m1084-5.pdf | 14 | A4 | `0b27ab61791f5099a6128db4fb6c12ba481892465dab7e53d2c54febf615b542` |
| rr18 | itu-radio-regulations-2024-volume-2.pdf | 811 | 18 | `764d42e06ad8a6ee01a3c0cb609539555cb158eb6e054b966e066ed37686b6ac` |
| vdes | itu-r-m2092-2.pdf | 159 | A3-4.3.6 | `3203b66127ef69a25ae9fbac995702fb947d67feaec30bb812381c36d448523b` |
| msc593 | imo-msc-593-111.pdf | 7 | 2 | `91b451b9db39e292eedc8323414ed051f985c678c820da03d4db95f812796b03` |
| janus | ANEP-87 EDA V2 E.pdf | 108 | 2.1.1 | `dc198a479157a891abe87987180ed2969647b24ed7644f2091b7790d84111549` |
| bpv7 | rfc9171.pdf | 53 | 5.6 | `7f3d6592f8ab3158121ccee4d90f9038a2e96fcc262d638958c9c7c18d2ce6f8` |
| tcpcl | rfc9174.pdf | 62 | 5.2.3 | `b4a5f15084c66925ee772625a8d1fb73739c2a9167c8e47285b7ef68f7ebf7c1` |
| rfc9172 | rfc9172.pdf | 35 | 3 | `d91d9ee280a984a51760274001aa0721263e9f1ebcb6ccc10ae339e1f7a734b2` |
| rfc9173 | rfc9173.pdf | 51 | A.4 | `3e858fe00f648ac7b1676ee563185d0cc3ed3e1b8ad792c89b26499b60c9b267` |
| rfc9713 | rfc9713.pdf | 5 | 2 | `6314a89cd70b26d303b223252482129fc175734bd561580a9dedacf454373fde` |
| rfc9758 | rfc9758.pdf | 26 | 6.2 | `9ea74ac37647e759341bd5d9d94202776bcac637509474494842e3b98300d312` |
| ieee754 | 754-2019.pdf | 84 | 3.6 | `0f5db8c307eed9d8e99596136d76cd632c560a5998499263986179db52435a5d` |
| rfc791 | rfc791.txt | 51 | 3.2 | `6cfb387fcecfc1b72f2f69343c5b6951b5d263d708162e2b5c66ab8f394f6265` |
| rfc1122 | rfc1122.txt | 116 | 3.2.1.3 | `9f526e6bebc868324fedb90aebbcf6e5b15c53fd373ca5d5ce1c2cdcd264e04f` |
| rfc3561 | rfc3561.txt | 37 | 10 | `b3294169ed3e0cf87c1acc1d99ac8b428eec279c563d64fb10cc1c902a60d579` |
| rfc3626 | rfc3626.txt | 75 | 3.3 | `722a7b5838ac29fe71aa48fa91ae619ab1ef8c128a754a84a98d705cefe17580` |
| rfc8259 | rfc8259.txt | 16 | 4 | `61a5378f4255c720beb2a4b4a63b29540147c140f36988bf086291989b4cd2d7` |
| — | rfc1662.txt | — | — | `97fc11c5117461af5bdb8f3076f8d2e4d52c81935ab144cd4f50cb41e3aef2c1` |
| — | itu-r-m1371-6-contents.html | — | — | `3c954230bfe9a65fbd5551c091f7d5bd3bd789ed1c4dd56c1b9ef83b8e071add` |

## M.1371-6 reference warnings

The nine unresolved references below retain their printed labels. Nearby clauses are leads for manual review. They do not establish corrections to the recommendation.

| PDF page | Printed reference | Interpretation |
| --- | --- | --- |
| 17 | §5.2.8 | External COMSAR.1/Circ.32/Rev 3 antenna guidance. |
| 53 | A3-3.2 | Missing internal label. Compare the long-range transmission procedure in A3-2.3. |
| 55 | A7-3.3.14 | Message 16 appears under A7-3.14. |
| 86 | Annex 4 | External M.1084 channel designators. Use the channels index. |
| 100 | §3.27 | The row describes Message 28, indexed at A7-3.26. |
| 111 | A3-3.2 | Same missing label as p. 53. Compare A3-2.3.3–4 for Message 27. |
| 135 | Fig. 45 | A7-3.19.1 points to Figure 39 for the navigation aid reference point. |
| 154 | Fig. A2-2 | Figure 2 shows the transmitter output envelope. The printed label differs. |
| 156 | A1-2.1.8 | The range exceeds A1-2.1.6. Compare the three locating devices under A1-2.1.5.1–3. |
