# ARDORA standards evidence

Use the [edition index](index.md) or [CSV inventory](inventory.csv) to find
the sources, selected catalog statements and requirement decisions for
each edition. For example, the [AIS catalog](itu/r-m1371-6/catalog.md) selects
statements for protocol review. The [AIS decisions](itu/r-m1371-6/requirements/)
also cover conditions, alternatives and material outside the modeled scope.

The [conformance summary](../conformance/status.md) separates applicability,
source availability, evidence, execution and verdicts. It also distinguishes
target depth from the level reported for a specific profile.

Each decision has one home in an edition's `requirements/` directory.
The [cross-edition inventory](inventory/README.md) links decisions to
sections, objects, references and applicability. Consult the
[conformance campaign](../../audit/campaign/README.md) for observations
and remaining work. A decision count cannot establish conformance.

## Supporting editions

For the eight [assessed dependencies](../../audit/campaign/dependencies.md) and five
remaining editions without requirement rows, follow **Interpretations**
in the [edition index](index.md). The decision applies to the current
campaign. It records why a source matters and where its use stops.

| Decision | Editions | How to use the source |
|---|---|---|
| Applicable dependency | IEEE 754-2019, M.1084-5, M.1371-5, RFCs 791, 1122, 3561, 3626 and 8259 | Apply the selected format or rule to the identified profile. |
| Reference only | IEEE 802.15.7-2018, P3324/D5.7 and RFC 1662 | Consult for context or an independent calculation. |
| Excluded | IEEE 1363-2000 and 802.15.7a-2024 | Reconsider if a profile adopts the relevant mechanism. |

For example, the [numeric observation codec](ieee/754-2019/interpretations.md)
depends on binary64 representation. Its rules for negative zero belong to
the application. Neither the dependency nor the fixture establishes
conformance to IEEE 754 as a whole.

When adding an edition without requirement rows, record its decision and
basis in `interpretations.md` beside `sources.csv`. Use **Future target**
only when a project plan identifies a specific implementation target and
link that plan. Keep [requirement applicability](inventory/applicability.csv)
for individual requirement decisions.

## IEEE source records

The [IEEE 754 catalog](ieee/754-2019/catalog.md) covers numeric observations. The [2018 base standard](ieee/802157-2018/sources.csv)
and its [2024 amendment](ieee/802157a-2024/dependencies.csv) have separate
records. The [P3324 source](ieee/p3324-d5-7/sources.csv) is draft D5.7
with revision marks. Check the original before interpreting changes.
The three optical sources and [IEEE 1363](ieee/1363-2000/sources.csv)
have no assessed requirement rows in this campaign.

## Reproduce the inventory

The paths in each `sources.csv` resolve from the ARDORA archive. Each
entry identifies the original, its SHA-256 digest, the processed manifest,
the document ID and the selected pages. The [Radio Regulations](itu/radio-regulations-2024-volume-2/sources.csv)
have two indexes of the same original. The campaign uses Appendix 18 on
PDF pages 332–337. The full-volume index supports broader searches.
The historical ANEP-87 A v1 catalog has no original in the current archive.

Run these commands from the checkout root. The first two check the public
evidence. The [verification workflow](../../../../.github/workflows/verification.yml)
calls the shared validator at a pinned revision on GitHub. To reproduce
that job locally, use the same revision of `standards-tools`. The last two
commands require the project archive. Use a new directory for each export.

```sh
make check-project
../standards-tools/bin/standards-conformance .
make check-standards
../standards-tools/bin/standards-inventory . --archive ../ardora-standards --locations out/standard-locations
```

The archive check compares every processed corpus with its edition pin.
An added or removed index, changed source digest or duplicate manifest
requires a review of the edition records. The public campaign tests also
compare supporting observations with the paired fixture selections and
digests. Historical library digests identify the builds used for each run.

See the [archive checks](archive.md) for sample lookups and source limits.
After updating edition records, refresh the index with
`../standards-tools/bin/standards-inventory . --write`. Keep source
documents and processed indexes in the project archive.

## Find a passage without a clause match

Search all pages with
`../standards-tools/bin/standards-pages ../ardora-standards --search interrogation --document itu-r-m1371-6`.
Use the returned page and document ID to check the original. A page can
contain references to a clause as well as its defining text.
