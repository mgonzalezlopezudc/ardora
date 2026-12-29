# Observatory X · When delivery order changes a warning

**Delayed delivery cut adaptive recall from 68% to 47.7% in the primary
setting, even though the same 8,900 packets arrived.** With separated
bias pulses the adaptive detector still made the fewest combined errors.
Moving the second bias pulse into the next frame gave the fixed triple
the lowest error count at the same capacity and radio allowance.

[Study design and reproduction](../../../showcases/observatoryx/README.md) ·
[Prompt reference](../ix/holdout/pairs.csv) · [Variable timing](variable.csv) ·
[All settings](summary.json) · [Controls](controls.csv)

## Six delivered packets, one missed patch

At minute 620 on the first day of seed 9001, a patch appeared at sites
43 and 44. Both sites reported in three consecutive 20-minute frames,
and all six packets arrived in both simulations. Follow the receipts in
runs 27 and 28 of the full campaign.

| Acquisition minute | Prompt receipt | Variable receipt | What shore can use in the variable case |
|---:|---:|---:|---|
| 620 | 625 | 670 | A newer report from each site is already on file. |
| 640 | 645 | 645 | These are the first reports seen. Both sites are high. |
| 660 | 665 | 710 | At 50 minutes old, both reports have expired. |

With prompt delivery the fixed pair warned at 625, and adaptive warned
at 645 because the second batch confirmed persistence. When the second
batch arrived first, only the fixed pair warned, at 645. The older batch
could no longer supply a previous observation, and the final one was too
old to trigger a warning. A fixed triple never had a third site.

## What changed across 1,200 patches?

In IX's primary setting, failures affect every site in the same frame,
the gateway admits at most two packets and each instrument can afford
six attempts per day. Bias pulses are 60 minutes apart. The channel
corrupted 3,782 of 15,594 attempts and the gateway discarded 2,912 for
lack of space. The radio energy cost was 23.391 J across 40 deployments.

All 8,900 admitted packets reached shore under both timings. With
variable timing, 1,116 arrived at age 30 minutes and 1,128 at age 50.
Of the 8,900 packets, 449 arrived after a newer flag from the same
site. These counts overlap because some overtaken packets had expired.

| Rule | Prompt hits | Variable hits | Variable misses | Variable unmatched | Variable errors | Variable p95 delay |
|---|---:|---:|---:|---:|---:|---:|
| Pair | 1,110 | 1,086 | 114 | 971 | 1,085 | 45 min |
| Triple | 381 | 287 | 913 | 0 | 913 | 50 min |
| Adaptive | 816 | 572 | 628 | 0 | 628 | 50 min |

The [paired outcomes](timing.csv) show why fewer errors can hide poorer
detection. Variable timing cost the pair 24 hits on balance but also
removed 80 unmatched warnings, so the pair made 56 fewer errors. Adaptive
had no unmatched warnings to lose and missed 244 more patches. Its mean
error count per deployment was still 11.425 below the pair and 7.125
below the triple under variable timing.

Changing the bias spacing alone reverses the ranking. With consecutive
bias pulses, adaptive caught 562 patches but issued 329 unmatched warnings.
Its 967 errors exceeded the triple's 911. In contrast, cutting the radio
allowance alone to two attempts a day denied 3,830 transmissions and
reduced radio use to 17.646 J. Adaptive still had the fewest errors
under separated bias, though it caught only 389 of the 1,200 patches.

Across all eight settings with separated bias, adaptive made the fewest
errors under variable timing. The triple led in seven of the eight
persistent-bias settings. With independent failures, two gateway places
and six affordable attempts, adaptive narrowly led the triple by 770
errors to 775. A five-error gap across 40 deployments gives little
reason to favour one rule without more observations.

## What the controls establish

The [seven controls](controls.csv) include a silent sector, complete
channel failure, ideal two-site and four-site events, shared bias alone
and two tests of the 40-minute freshness limit. In the last two tests,
all 360 packets reached shore. At exactly 40 minutes each rule caught
all 30 patches. At 41 minutes every rule missed every patch. With the
channel closed, the gateway discarded all 270 corrupt packets and the
sites still spent 405 mJ transmitting. When two biased instruments
reported in successive frames without a patch, pair and adaptive each
issued 30 unmatched warnings. The triple issued none.

## Interpreting the comparison

Each rule sees the same stream within a simulation. The scorer credits
one warning per patch, within 240 minutes of onset, if at least one
selected witness was inside the patch at acquisition. Every other
warning counts as unmatched, including repeats. Errors add misses and
unmatched warnings with equal weight. The 95th percentile of delay uses
detected patches only, so losing slow detections can make it fall.

The campaign reuses 40 deployments from [IX](../ix/README.md), each
with 30 patches. For a given setting, the deployment supplies the
independent paired observation. The [summary](summary.json) retains
IX's paired Student intervals and threshold calculation for the primary
setting under both timings. The variable timing results are descriptive
sensitivity checks on those same calendars. Replaying a calendar with
a different hold does not supply another independent observation.

The native probe exercises packet serialization, error marking, gateway
admission, backhaul delay and online warning decisions. It imposes
indexed channel error states and fixed costs per attempted transmission.
An operational choice would require local measurements of bias
persistence, delay, failure dependence and the relative cost of a miss.

## Reproduction record

The [source and result hashes](manifest.json) cover 1,287 completed
simulations, including the seven controls. The prompt output is stored
once as [IX's reference CSV](../ix/holdout/pairs.csv). The [release build
record](build.json) identifies the exact binaries, generated configuration
and paired timing calculation. The Git revision is the base of a working
checkout that included parallel changes. Use the binary and source hashes
to distinguish builds.

A first full campaign was rejected because a concurrent release rebuild
changed the ARDORA library on disk. A fresh run completed with unchanged
libraries. We then tightened the checks on event order and paired
scores. The reader now rejects a warning that precedes the receipt
that triggered it, and the comparison rejects delays and histories
inconsistent with the recorded detections. Repeating the campaign with
these checks and the final release build reproduced the same controls,
comparisons and summary byte for byte. All 640 prompt deployments
reproduced IX byte for byte. An independent replay of run 28 also
reproduced the variable shore trace.
