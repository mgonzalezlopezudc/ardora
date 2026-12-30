# ARDORA reference releases

## Development after v0.1.0

The development tree extends [fragment handling](doc/project/evidence/protocol/bpv7/fragment-reassembly.md)
and adds [adaptive waiting](showcases/observatoryxiv/README.md).
The [new studies and replay](plan/pending/ardora-v0.2.0.md) use separate
evidence so the published reference remains reproducible.

If you call the C++ fragment helpers directly, rebuild against the new
headers. Use `BundleEncoding::canFragment` in place of
`canRefragment`. It also accepts eligible whole bundles, so check
`decoded.fragment` separately when only existing fragments qualify.
For relay splits, pass the parent wire bytes to
`BundleStore::admitFragmentSet` so it can check child payloads and
private block bytes against the original. Locally originated sets can
still omit that argument.

## v0.1.0 · 29 December 2026

[Release archives and checksums](https://github.com/mgonzalezlopezudc/ardora/releases/tag/v0.1.0)
and the [published manual](https://mgonzalezlopezudc.github.io/ardora/)
correspond to `507128a0`. Both the
[regular](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52607437398)
and [extended](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52608228066)
checks passed on that revision.

This reference retains the rc.2 simulator and uses OMNeT++ 6.5.0
with stock INET 4.8.0. The
[additional checks](audit/phase-g/README.md) cover 24 earlier test
opportunities, including unsupported extension-bearing fragments.
Research runs can now record the source tree from an extracted reference
archive without a Git checkout.

The [replay dataset](audit/reference/README.md) adds two simultaneous
satellite downlinks, within-deployment acoustic forecasts and recovery
after an outage. Keep these results separate from the rc.2 studies.
The satellite comparison changes the capture threshold, the acoustic
records do not establish JANUS v4 receiver performance, and the warning
study uses synthetic outages. The [hosted checks](audit/rc2/README.md)
apply to rc.2.

## Proposed v0.1.0-rc.2 · 29 December 2026

This candidate corrects TCPCLv4 shutdown. When a new transfer crosses
a session termination message, the endpoint now refuses it with reason
0x06 and accepts no payload. Repeat studies that depend on the peer's
response during shutdown before combining results across versions.

Use [commit 2ed5ff41](https://github.com/mgonzalezlopezudc/ardora/commit/2ed5ff41c2af4997c19fea21dfec0788fcc50fd3)
with OMNeT++ 6.5.0 and INET 4.8.0. The proposed name reserves no Git tag.
The [qualification record](audit/rc2/README.md) covers 445 release
fixtures on the rebuilt library. Debug verification combines 104
rebuilt results with 341 earlier passes on unaffected code.

The results archive includes a satellite trace replay, cross-site
acoustic evidence and Observatory XII packet histories. Run
`sh replay.sh` from the extracted results directory. The two-satellite
estimate projects interference from a recorded schedule, and the
acoustic observations cannot calibrate a JANUS v4 receiver.

### Verify the second candidate

```sh
revision=2ed5ff41c2af4997c19fea21dfec0788fcc50fd3
_scripts/check-reference-archive "$revision"
_scripts/reference-archive "$revision" > ardora-50e4d83624d1.tar.gz
sha256sum ardora-50e4d83624d1.tar.gz
```

Two exports matched byte for byte. The checker verified all 5,866 Git
files and the additional `ARDORA-TREE` identifier
`50e4d83624d1abe06bc563606e9d5cef30bc649b`. The ZIP checksums identify the prepared
manual and results. Rebuilding them can change the archive metadata.

| File | SHA-256 |
|---|---|
| ardora-50e4d83624d1.tar.gz | `d72753314eb2d396965eafb921a5a1ace50709e82b94e7570eed8fc096e5e28f` |
| ardora-manual.zip | `d8c374c6b9f109327966c3853e0c99f02ccfde976fdaa44008c9e5f982632be8` |
| ardora-results.zip | `baf4497143f4b45934b61ce8fe6399a39e1845e6d4c26d0cfc9f8d70d89e2444` |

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

## Upload or resume a reference draft

Use [the draft uploader](_scripts/upload-draft-assets) after the release
checks have passed and the approved draft exists in
`mgonzalezlopezudc/ardora`. Keep publication separate. The helper can
add missing files to a draft, but it never creates a tag, replaces an
asset or publishes a release.

Prepare the archives and a `SHA256SUMS` file in the same directory.
Check that the manifest lists every intended archive exactly once, using
the plain filenames and checksums from `sha256sum`. The helper includes
the manifest itself. It checksums a private copy before contacting
GitHub, so choose a local `TMPDIR` with room for one full copy.

Use Python 3.11 or later on Linux, curl and an authenticated GitHub CLI.
Supply the numeric draft ID, tag, full target commit SHA and asset directory.
The draft must target that exact commit and have the prerelease option off.

```sh
_scripts/upload-draft-assets "$draft_id" "$tag" "$commit" "$assets"
_scripts/upload-draft-assets --check "$draft_id" "$tag" "$commit" "$assets"
```

The first command sends one file at a time and shows curl's progress.
Each attempt has a 20-second connection limit and a 900-second overall
limit. A transfer below 256 KiB/s for 60 seconds also stops. For a known
slow connection, adjust `--min-rate` in bytes per second and `--max-time`
in seconds. After a timeout or transient failure, the helper waits for
curl to exit, checks the draft and retries a missing file once from the
beginning. A file that GitHub already received passes verification even
if its upload response was lost.

Keep a single uploader active per draft. After an interruption, confirm
the previous process has stopped and repeat the first command with the
same inputs. If a partial, extra or mismatched asset blocks the upload,
inspect it on GitHub before deciding how to resolve it. The second
command checks the complete set of names, upload states, byte counts
and SHA-256 digests without sending files. Repeat that check before
publication alongside the existing revision, CI, manual and tag checks.
