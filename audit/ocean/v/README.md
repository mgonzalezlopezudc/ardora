# Observatory V — 180 days of short-event detection

**Require a second nearby reading before dispatch in this scenario.**
P1 and P2 received identical samples in each paired deployment. With
corroboration, unmatched warnings fell from 4,353 to one across 12
deployments. The system also detected six more events. A single spike
can otherwise consume a sector's two-hour warning allowance.

[Programme](../../../plan/pending/maritime-u61-u70.md) ·
[Reproduce](../../../showcases/observatoryv/README.md) ·
[Offline explorer](../../../showcases/observatoryv/doc/explorer.html) ·
[Recorded results](runs.csv)

## Paired deployments

The [frozen inventory](manifest.json) covers seeds 800–811, four policies,
1,024 sources and 16 collectors. Each run contributes 180 event onsets
and 13,271,040 site checks. Each row gives the mean over deployments
and the observed seed range in parentheses. Warning and expiration counts
are totals over all twelve deployments per policy. The ranges describe
these seeds only.

| Policy | Fresh map, % | Event recall, % | Unmatched warnings | Expired readings |
| --- | ---: | ---: | ---: | ---: |
| P0 periodic | 97.03 (96.99–97.03) | 32.55 (26.67–39.44) | 2,173 | 486,913 |
| P1 rotating | 97.45 (97.45–97.45) | 95.60 (92.78–98.33) | 4,353 | 863,020 |
| P2 corroborated | 97.45 (97.45–97.45) | 95.88 (93.89–98.33) | 1 | 863,020 |
| P3 responsive | 99.98 (99.98–99.98) | 99.91 (99.44–100) | 1 | 163 |

P3 combines dynamic dispatch, collector choice and replication. It
registered 4,389,015 attempts via non-home vehicles, including retries,
and suppressed 21,875 duplicate arrivals. Its mean sensor radio demand
was 837.22 J per deployment compared with 783.06 J in P2. Its minimum
continuous segment separation was 20.9154 m, using ideal emergency
holds. Each run recovered from five injected vehicle outages. See the
[fleet assumptions](../../../showcases/observatoryv/FLEET.md) before
interpreting the energy or separation numbers.

All twelve P3 runs exceeded 95% freshness and 80% recall. Every policy
had zero sites offline at the end and zero samples missed for lack of
energy. The 1% offline objective is weak here. On a normal slot supply
minus idle demand is 8.4 mJ, exceeding even a 2 mJ reading and two
3 mJ transmission reserves. The six lean intervals could consume at
most 6 × 216 × 0.032 = 41.472 J in total against at least 92 J initially.
No conclusion about survival under scarce power follows.

## Why two events were missed

P3 detected 2,158 of 2,160 events. Both missed patches began exactly
at the start of the three-slot interruption. Diagnostic replays reproduced
the complete original summary rows. Slots and sectors below are zero-based.

| Seed | Onset slot | Sector | First receipt slot for affected readings |
| --- | ---: | ---: | ---: |
| 803 | 3,060 | 10 | 3,063 |
| 807 | 11,700 | 6 | 11,703 |

In seed 803 only site 703 supplied a high reading acquired in the last
event slot and delivered in the first recovery slot. In seed 807 sites
418 and 428 did so, but their columns were two apart. Earlier readings
were already older than 40 minutes at the close of that slot. No eligible
pair remained. To inspect either run after building the study, pass
`803 3 180` or `807 3 180` and an existing empty directory to the
`study` binary. In `observations.csv`, E rows specify onset, sector,
column and row. R rows record arrival slot, site, acquisition slot and
high flag. The first slot with service satisfies slot modulo 2,160 = 903.

## Controls and scope

The [matched access controls](checks.txt) each attempted 6,400 packets.
The reduced tone, distance and slotted profiles delivered 5,210, 5,212
and 1,810 respectively. The 2-packet difference is insufficient to
recommend a protocol. The slotted case concentrates synchronized
traffic. The [access model](../../../showcases/observatoryv/CHANNEL.md)
uses synthetic scheduling guards and power ratios. It cannot establish
the relative performance of full T-Lohi, DACAP and Slotted FAMA stacks.

The independent peer accepted 512 archived IV contacts and checked
18 externally generated BELLHOP delays separately. It rejected 14
mutations. Both inputs are simulated. [Empirical qualification](../../../showcases/observatoryiv/CALIBRATION.md)
remains blocked at most 32 candidate holdout groups overall against
at least 240 per bin. No field or hardware claim follows.

The release simulations took 183.55 seconds with five concurrent workers,
excluding compilation, controls and independent scoring. Local release
and debug short runs matched byte for byte on summaries, controls, tracks
and timeline. The independent Python scorer rebuilt freshness, receipts,
alerts and hits from the full seed 800 P3 [receipt log](observations.sha256)
and checked aggregate invariants across all 48 rows. The [timeline](timeline.csv)
retains only the last warning sector per slot. The [track](track.csv)
covers the first two days. The two Fusion Qtenv snapshots show archived
states, separate from the standalone simulation.
