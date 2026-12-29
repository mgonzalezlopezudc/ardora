# Observatory XI · Recovering a late warning

**Keeping a short history recovered 49 warnings on the same 8,900
packets.** Across 1,200 patches, the original detector caught 572
and the revised detector caught 621. Neither issued an unmatched
warning in this setting. When sensor bias persisted into the next
frame, the same change gained 51 detections, lost three and produced 57
additional unmatched warnings. The value of that history therefore
depends on how often nearby instruments make the same mistake twice.

[Model and reproduction](../../../showcases/observatoryxi/README.md) ·
[All settings](summary.csv) · [Paired comparisons](contrasts.csv) ·
[Inputs and result hashes](record.json)

## The report that arrived second

At minute 34,020 of seed 9001, a patch covered instruments 14, 15,
22 and 23. With only two places per frame at the gateway, shore
received the following evidence.

| Arrival minute | Observation minute | Sites | What shore could infer then |
|---:|---:|---|---|
| 34,025 | 34,020 | 22, 14 | Two neighbours reported high once. |
| 34,065 | 34,060 | 15, 14 | The initial reports had passed their 40-minute freshness limit. |
| 34,070 | 34,040 | 14, 15 | Both sites were also high in the preceding frame. Those readings were only 30 minutes old. |

The original detector ignored the last two reports because newer
ones were already on file. Reconstruction places the reports in
acquisition order and issues the warning at minute 34,070, when
the fourth reading needed to confirm persistence actually arrived.
The alert came 50 minutes after onset even though all four readings
were within the 40-minute age limit.

The tolerant detector can warn with just three of those four
observations. Under separated bias pulses, this raised detections
from 621 to 640. With consecutive bias pulses it raised detections
from 610 to 621 and unmatched alarms from 386 to 392. The original
adaptive rule in that second setting caught 562 patches with 329
unmatched alarms. If a miss and an unmatched alarm count equally,
the original rule made 967 errors, reconstruction 976 and tolerance
971.

## Where did the energy go?

The primary comparison uses shared losses within a frame, separated
bias pulses, two gateway places per frame and six affordable
transmissions per site each day. The table keeps the reconstruction
rule fixed. Every row had zero unmatched warnings and a 95th
percentile delay of 50 minutes among detected patches. Energy columns
sum all 40 deployments. The same 11,612.16 J of sensing energy applies
to every row.

| Gateway and retry policy | Hits | Detection | Site radio (J) | Relay (J) | Coverage | Mean age (min) |
|---|---:|---:|---:|---:|---:|---:|
| Original | 621 | 51.8% | 23.391 | 13.350 | 54.75% | 9,751 |
| Oldest information first | 627 | 52.3% | 23.391 | 13.350 | 57.09% | 9,565 |
| Deadline admission | 621 | 51.8% | 23.391 | 11.658 | 53.17% | 10,007 |
| Selective retry | 863 | 71.9% | 27.000 | 16.013 | 56.46% | 9,530 |
| Limited relay energy | 603 | 50.3% | 23.391 | 12.525 | 54.57% | 9,787 |
| Limit and deadline | 614 | 51.2% | 23.391 | 11.208 | 53.08% | 10,030 |
| All four policies | 844 | 70.3% | 27.000 | 13.119 | 57.62% | 9,565 |

**Age and coverage answer different questions.** Only high readings
travel. A site may go days between reports, and until its first
receipt shore has no defined age for that site. Coverage is the
fraction of the 64 sites' total observation time after a first
receipt. During that time the [age calculator](../../../examples/maritimegateway/scripts/observation_freshness.py)
integrates time since acquisition of the newest delivered reading.
The table divides total area by total covered time. Giving priority
to sites with unknown or old readings improved both measures. With
the tolerant detector the same priority change reduced detections
from 640 to 630, since a second report from a recently served site
can be exactly the evidence that confirms a warning.

**Rejecting a late report can help a later one.** With unlimited relay
energy, the deadline test rejected 1,459 packets before checking
capacity. Of these, 331 would already have lost the capacity contest.
The remaining 1,128 would have arrived too late. Rejecting them saved
1.692 J of forwarding and reduced total queue residence from 78,660
to 27,900 packet-minutes, while losing updates that still counted
towards coverage. When the relay could afford only eight forwards per
day, checking the deadline first also recovered 11 detections.

## When is a retry useful?

In the primary model every retry gets another draw, shared by all
retrying sites in that frame. The 2,426 repeats increased radio use
by only 2,406 attempts because 20 later first transmissions lost
their energy allowance. With just two affordable attempts per site,
950 repeats displaced 950 first attempts. In that case reconstruction
caught 481 patches with retries and 429 without them.

The [alternative channels](../../../showcases/acousticsensitivity/channel.py)
use the same flags and gateway but a separate loss stream. Compare
within each row. Only the independent channel draws again for an
immediate retry. The other four retain the outage for both attempts.

| Channel | Hits without retry | Hits with retry | Extra radio energy (J) |
|---|---:|---:|---:|
| Independent | 669 | 882 | 2.640 |
| Whole sector | 600 | 600 | 3.939 |
| 2 × 2 tile | 646 | 645 | 3.239 |
| Persistent site | 699 | 697 | 2.696 |
| Persistent tile | 726 | 726 | 3.161 |

When an outage lasts through a repeat, the lost allowance can even
prevent a later observation from reaching shore. Before enabling
retries, measure recovery over the intended retry interval and
include feedback costs. The synthetic model assumes free, reliable
feedback and known gateway holds.

## How strong is the comparison?

Each deployment covers 30 days with one patch per day. IX's scorer
credits one warning within 240 minutes of onset when at least one
selected witness came from the patch during its three active frames.
All other warnings, including repeats, count as unmatched. The new
detectors retain every contributing reading for the persistence test.
Detection probability is the fraction of patches credited. The
95th percentile uses only those detections and can fall when slow
warnings disappear.

The Python model matched all 640 [prompt](../ix/holdout/pairs.csv)
and 640 [variable](../x/variable.csv) baseline rows, including
ordered receipt hashes and per-day delays. The [paired intervals](contrasts.csv)
resample the 40 calendar differences 2,000 times. Reconstruction
gained 1.225 detections per deployment with a pointwise 95%
bootstrap interval of 0.95 to 1.50. The oldest-first gain of 0.15
ranged from −0.05 to 0.375. These intervals describe variation among
the same synthetic calendars used in earlier studies. The comparisons
across settings are exploratory, with no adjustment for multiple
comparisons. The results establish sensitivity to modeled costs,
outages and bias. They provide no field estimate of those quantities.
