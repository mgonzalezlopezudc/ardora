# ARDORA reference releases

## Proposed v0.1.0-rc.1 · 29 December 2026

This candidate fixes Class A AIS reporting during and after a turn. The
heading average now weights elapsed time, so extra scheduling calls no
longer bias it. A deviation of exactly 5° interrupts recovery. Repeat
studies of maneuvering vessels before combining their results with
older runs.

Use [commit 0e1ff35f](https://github.com/mgonzalezlopezudc/ardora/commit/0e1ff35fd6cc3df61f5194b995539a1619c2627f)
with OMNeT++ 6.5.0 and INET 4.8.0. The proposed name reserves no Git
tag. Later changes on main are outside this candidate.

The [qualification record](audit/qualification/README.md) covers 443
native fixtures per build, supplementary TCPCL peers and eight injected
faults. All seven jobs passed in the [hosted verification run](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52539485539).
These results cover specific profiles. Shared-channel VDE protection
still depends on the receiver margin, and the Askö recordings cannot
calibrate the version 4 JANUS receiver. Observatory IX uses synthetic
observations.

### Verify the source

From a checkout containing the candidate and the archive checker, run

```sh
revision=0e1ff35fd6cc3df61f5194b995539a1619c2627f
_scripts/check-reference-archive "$revision"
_scripts/reference-archive "$revision" > ardora-c7eb1ed94a30.tar.gz
sha256sum ardora-c7eb1ed94a30.tar.gz
```

The checker compares two independent exports, then verifies each path,
Git blob, executable flag and the embedded tree identifier. The source
contains 5,744 Git files plus `ARDORA-TREE`, whose value must be
`c7eb1ed94a301fc37fb631e9aa024c354fe50ffa`. The table identifies the
prepared files. It makes no claim that rebuilding the manual or results
will produce identical ZIP bytes.

| File | SHA-256 |
|---|---|
| ardora-c7eb1ed94a30.tar.gz | `f00ca15454dff870d2551f4855b452791102868b3d9f325eaaa5f8b4ec7814c9` |
| ardora-manual.zip | `4b49a8b8e92b32ec806b230c42773bb1cf2e41dadb9d5bcbbb3ffc901759255a` |
| ardora-results.zip | `8deabfe0a4c695ef2ec36609a99ad255523b62e171566e4bdac68853c2594986` |

### Versioning

Use `vMAJOR.MINOR.PATCH`, with `-rc.N` for successive candidates.
During the 0.x series, increment MINOR for new capabilities or incompatible
changes to scenario parameters, result schemas or model assumptions.
Reserve PATCH for compatible fixes. Document changes to simulated outcomes
even when inputs remain compatible. Freeze the public interfaces at 1.0
and increment MAJOR for subsequent incompatible changes. Give changed
candidate contents a new identifier and retain the old checksums.
