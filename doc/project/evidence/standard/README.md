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

## IEEE source records

Five IEEE documents are indexed for reference. The [2018 base standard](ieee/802157-2018/sources.csv)
and its [2024 amendment](ieee/802157a-2024/dependencies.csv) have separate
records. The [P3324 source](ieee/p3324-d5-7/sources.csv) is draft D5.7
with revision marks. Check the original before interpreting changes.
These three sources, [IEEE 754](ieee/754-2019/sources.csv) and
[IEEE 1363](ieee/1363-2000/sources.csv) have no assessed requirements in
this campaign.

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

See the [archive checks](archive.md) for sample lookups and source limits.
After updating edition records, refresh the index with
`../standards-tools/bin/standards-inventory . --write`. Keep source
documents and processed indexes in the project archive.

## Find a passage without a clause match

Search all pages with
`../standards-tools/bin/standards-pages ../ardora-standards --search interrogation --document itu-r-m1371-6`.
Use the returned page and document ID to check the original. A page can
contain references to a clause as well as its defining text.
