# JANUS standards family

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Standards test procedure](https://github.com/mgonzalezlopezudc/inet/blob/ef94929e863362c38c09483343cd15b94ec61b4e/doc/project/guide/derive-tests-from-a-standard.md)

**ANEP-87 Edition A Version 2, 27 February 2024, is the sole governing publication.** NATO promulgated it under STANAG 4748. The letter on physical PDF page 3 supersedes Edition A Version 1. Use the [2024 statement catalog](../../standard/anep87-av2/catalog.md) for new claims.

ARDORA implements packet version 4 only, with Band A timing. The Table I notes describe how to interpret other packet versions. ARDORA rejects them before delivery, scheduling or forwarding. See the [edition decision](../../model/janus/edition-comparison.md).

## Source identity

Use the local file `ardora-standards/ANEP-87 EDA V2 E.pdf`, SHA-256 `dc198a479157a891abe87987180ed2969647b24ed7644f2091b7790d84111549`. All 108 pages are indexed as `anep-87-a-v2`. Page numbers in the catalog include front matter. From the project root run

```bash
lookup=.agents/skills/ardora-standards/scripts/lookup
"$lookup" janus status
"$lookup" janus get clause 2.1.1
"$lookup" janus get clause B
"$lookup" janus get clause C
```

Check the actual PDF for equation exponents and table columns. Table I notes on p. 17 distinguish the packet versions. Use Chapter 2 for channel access and physical timing, Annex A for classes and Annex D for published applications. Section 2.2.3 cites STANAG 1475 for coexistence. This profile makes no separate underwater telephone conformance claim.
