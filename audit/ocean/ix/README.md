# Observatory IX · The cost of accepting two witnesses

**The adaptive rule had the fewest combined errors when bias pulses
were separated. The fixed triple won when bias persisted.** Each result
held across eight combinations of transmission losses, capacity and energy
in a synthetic sector. The ranking counts a missed event and an unmatched
warning equally. An operator who values recall above all else would choose
the fixed pair in every tested setting.

[Design and reproduction](../../../showcases/observatoryix/README.md) ·
[Previous annual comparison](../viii/README.md) ·
[Held-out deployments](holdout/pairs.csv) · [All settings](holdout/summary.json)

## Why the same exception helps and hurts

The [VIII detector](../../../showcases/observatoryviii/decisions.py)
normally waits for three nearby sites. It can accept two if both flag
two successive 20-minute frames. In VIII's ordinary annual study, the
exception never fired. IX deliberately includes stationary two-site events,
which no amount of waiting can turn into a third independent witness.

Consider the first day of held-out seed 9001. At minute 620, a patch
appeared at sites 43 and 44. Both reports reached shore at 625 and
both sites reported again at 645. The pair rule warned after five
minutes, adaptive after 25 and the triple never warned. Later that day
a common bias affected sites 52 and 53. When their reports arrived at
785 and 845, only the fixed pair warned. Moving the second pulse to
805 made the bias look like the real patch to the adaptive detector,
which now issued a second, unmatched warning.

## Primary comparison

Forty independent 30-day deployments contained 1,200 events, half
covering two sites and half four. All three rules read the same ordered
shore receipts. In the primary setting a shared failure could silence a
whole frame, the gateway admitted two reports per frame and each site
could afford six attempts per day. Bias pulses were 60 minutes apart.

| Rule | Hits | Recall | Misses | Unmatched | Combined errors | p95 among hits |
|---|---:|---:|---:|---:|---:|---:|
| Fixed pair | 1,110 | 92.5% | 90 | 1,051 | 1,141 | 45 min |
| Fixed triple | 381 | 31.75% | 819 | 0 | 819 | 45 min |
| Adaptive | 816 | 68% | 384 | 0 | 384 | 45 min |

Adaptive saved an average of **18.925 errors per deployment** against
the pair and **10.875** against the triple. The approximate 95% paired
Student intervals for adaptive minus fixed were [−19.798, −18.052]
and [−11.495, −10.255] respectively. Both upper limits were below the
prespecified −1 error threshold and both half-widths were under one.
The independent units were deployments, so neither the 1,200 events nor
the other settings supplied additional degrees of freedom.

The pair alone caught 330 events that adaptive missed, while adaptive
caught 36 that the pair missed. The net difference is 294 events.
For these aggregate counts the two rules break even when an unmatched
warning costs 294 / 1,051, about 28% of a miss. Below that price the
fixed pair has lower loss. These prices express a preference, with no
estimate of actual emergency response costs.

## Change one assumption at a time

All rows use the same event calendars. The first three numeric columns
count combined errors across 1,200 events per row. Only the primary
comparison has an inferential decision rule.

| Change from primary | Pair | Triple | Adaptive | Adaptive hits | Adaptive unmatched |
|---|---:|---:|---:|---:|---:|
| None | 1,141 | 819 | 384 | 816 | 0 |
| Fail each transmission independently | 987 | 634 | 363 | 837 | 0 |
| Allow 64 records per frame | 1,155 | 595 | 190 | 1,010 | 0 |
| Limit each site to two attempts per day | 1,178 | 930 | 561 | 639 | 0 |
| Move the second bias pulse to the next frame | 1,118 | 817 | 1,024 | 792 | 616 |

The primary streams offered 15,594 high records. Shared losses removed
3,782 and capacity removed 2,912, leaving 8,900 receipts. With two
attempts per site, energy denied 3,830 transmissions before the channel,
leaving 7,005 receipts after loss and admission. Total radio energy fell
from 23.391 to 17.646 J across the 40 deployments. The fixed full-sampling
schedule used 11,612.16 J in either case. The smaller radio budget
also cut adaptive p95 from 45 to 25 minutes. That apparent improvement
reflects lost detections. Warnings at 45 minutes fell from 167 to one.

The scoring rule credits a warning if **one** selected witness was in
the patch at acquisition. In seed 9023, zero-based day 25, site 12
reported in the final active frame. Twenty minutes later, biased sites
2 and 3 completed a triple with site 12, giving the sole 65-minute
adaptive hit in the primary panel. A credited warning does not establish
that all witnesses were responding to the patch. Similarly, 471 uses of
the persistent-pair exception yielded only 435 net extra hits over the
triple, since the two rules can warn at different times for one event.

## What was checked

The [development cases](development/pairs.csv) use seed 899 alone. The
[controls](holdout/controls.csv) cover a silent sector, complete outage,
ideal pairs and squares, and shared bias without any real event. The
last produced 30 unmatched pair and adaptive warnings and zero triple
warnings. Recall is undefined with no events. The [manifest](holdout/manifest.json)
records the interpreter version and source and result hashes. A second
full run reproduced the held-out files byte for byte.

These are deliberately concentrated stressors in one sector. Loss is
correlated across space within one frame, with independent draws
between frames. Bias is injected as high flags, so no threshold fit or
instrument calibration is implied. The fixed traffic, energy and +5-minute
arrival assumptions isolate the decision rule. No OMNeT++ packet execution,
field calibration, measured failure rate or fleet lifetime estimate enters IX.
