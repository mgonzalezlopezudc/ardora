# ARDORA conformance baseline

**Changing the terrestrial transmitter from 4 to 3 µW cost 16 deliveries
out of 192 at the same 3.125 W satellite setting.** The [V55 experiment](v55.md)
extends the earlier four profiles and tests an optional policy that
selects exclusive pair A when the terrestrial margin is unknown.
V55 remains partial because a configured power ceiling cannot establish
the margin of an unobserved receiver.

## What has been reviewed?

The [requirement dashboard](requirements.md) connects each historical
decision to its present test files. The [input register](inputs.csv)
maps those files back to requirements and identifies their shared helpers.
The [reference candidate](../qualification/README.md) builds on `bccdb26f`
and includes the AIS course-change correction and revised test inputs.
The original [requirement decisions](../conformance-current/requirements.csv)
come from `ae4dd94f`. They apply to the selected roles and profiles.

Of 178 requirements, the earlier review classified 170 as covered in
both builds. **159 of those 170 cite at least one fixture whose contents
have since changed relative to the combined indexes.** Start reassessment
with changes to stimuli, observation points and failure conditions.
A hash difference can also reflect a comment or a refactoring.
Even identical fixture text can exercise a different helper or model.

V55 is the one partial requirement. U01 needs the licensed sentence
definitions. J03, J04, J07, J08b, J16 and V01 remain outside the selected
profiles. The [original scope decisions](../conformance-current/README.md#profile-and-source-limits)
explain those boundaries. S01 and S02 are supplementary TCPCL scripts,
counted separately from native fixtures.

## How to check a checkout

Run `python3 audit/baseline/inventory.py` from the repository root.
It reads the working files, including unignored additions. It compares
the 440 regular fixtures and three resilience fixtures with the
[405-file index](../conformance-current/tests.csv), applying the
[53 later entries](../conformance-current/fixture-refresh.csv) by ID.
Together those indexes identify 418 distinct paths. Of the 443 paths
in this checkout, 133 match their indexed hashes, 285 differ and 25
have no entry. New files receive no automatic standards credit.

The register records SHA-256 digests of the fixtures, local quoted
headers, external Python post-run checks and the two TLS scripts.
Group digests flag changes to the ARDORA source tree, test support
and historical mapping. They do not resolve runtime dependencies,
external frameworks, compiler options or every scenario input.
A clean check establishes input consistency only.

After reviewing changes, use `python3 audit/baseline/inventory.py --write`
to generate a candidate register and dashboard. Inspect the diff, rerun
affected cases and document the execution scope separately before
accepting the new snapshot. The generator never changes historical grades.
