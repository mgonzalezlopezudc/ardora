# Observatory IX · When should two sites suffice?

In [VIII](../../audit/ocean/viii/README.md) every adaptive warning in the
annual comparison used three instruments. What happens when only two
instruments see a genuine patch, or when the same pair shares a bias?
IX calls [VIII's unchanged decision function](../observatoryviii/decisions.py)
on synthetic streams from one 8 × 8 sector. It tests a choice at shore.
It cannot estimate sea conditions, battery lifetime or packet reliability.

## Design before the held-out comparison

One deployment lasts 30 days, with 72 frames of 20 minutes per day. Each
day one stationary patch starts in a uniformly drawn frame from 6 to 59
and persists for three frames. Shuffle 15 horizontal pairs and 15 squares
of four sites across days. Place each in a uniformly chosen 2 × 2 block
using its top row for a pair. Independently place a biased pair in the
same way, starting in another draw from the same time range. Days with
overlap remain in the comparison. A site reports high if either cause is
present. All other readings are low.

Cross four factors on the same calendar. Each choice is a sensitivity
setting. None is estimated from observations.

| Factor | Settings | Why compare them? |
|---|---|---|
| Failed transmissions | One chance in four, drawn per attempt or shared across the sector for one frame | Preserve the marginal probability and vary dependence between sites. |
| Bias | Same two sites flag at offsets 0 and 3 frames, or 0 and 1 | Hold the number of injected flags fixed while making persistence misleading. |
| Shore capacity | 64 or 2 high records per frame | Prevent three simultaneous receipts under scarcity. A previous frame can still contribute a third witness. |
| Radio allowance | 9 or 3 mJ per site per day | Afford six or two attempts. A lost transmission still consumes energy. |

Each site reserves 2.1 mJ for every full sample. A high flag costs another
1.5 mJ to attempt, using the fast measurement and supplementary receiver
costs from [VIII](../observatoryviii/campaign.cc). The radio allowance
resets daily. A site with insufficient allowance skips transmission.
A random order, indexed by site and frame, resolves contention among
successes. Excess records expire immediately. All admitted records reach
shore at +5 minutes in that order. This isolates scarcity without modeling
VIII's queues, other traffic, retries, harvesting or moving collectors.

The fixed pair accepts one adjacent peer of the arriving site, the fixed
triple requires two. Adaptive normally requires two peers but also accepts
a pair if both sites flagged this frame and the previous one. Witnesses
expire after 40 minutes from acquisition, and a warning prevents another
in this sector for 120 minutes. Only the scorer knows the patch. Credit
a warning once if a selected witness was inside at acquisition and warning
delay from onset is positive and at most 240 minutes. Count every other
warning, including repeats, as unmatched. A miss remains in the recall
denominator. Report nearest-rank p95 delay among hits only. Zero events
leave recall undefined, and zero hits leave p95 undefined.

## How to decide

The primary setting combines sector-wide frame failures, separated bias
pulses, two places and six affordable attempts. Each miss and each
unmatched warning counts as one error. Equal cost is a study assumption.
Report both components so an operator can weigh them differently.
A meaningful improvement here saves at least one error per deployment
against **each** fixed rule. Use the paired adaptive minus fixed error
counts. Require the upper limits of both two-sided 95% Student intervals
to be below −1. Both comparisons must pass. Report constant differences
as observed with precision undetermined. All other settings are descriptive.

Develop on seed 899. Use 40 new independent 30-day deployments, seeds
9001 through 9040, once for confirmation. Forty pairs give an approximate
one-error half-width for a paired standard deviation of three errors
(2.023 × 3 / √40). Report achieved widths even if larger. No early stopping,
tuning, exclusions or extra replications. A missing run, changed stream
or failed control invalidates the panel. Separate ideal pair, ideal square,
silent, bias-only and total outage controls test both successful and
misleading warnings.

## Reproduce the study

Read the [results and worked example](../../audit/ocean/ix/README.md).
From the repository root, use Python 3.14.4 for an exact match to the
recorded interpreter. The study uses only the standard library and
the existing VIII decision module. It runs on one CPU without a native
build. Each invocation needs a fresh output directory.

~~~bash
set -e
work=$(mktemp -d)
study=showcases/observatoryix
archive=audit/ocean/ix
python3 "$study/test_run.py"
python3 "$study/run.py" "$work/development"
diff -ru "$archive/development" "$work/development"
python3 "$study/run.py" "$work/holdout" --holdout
diff -ru "$archive/holdout" "$work/holdout"
~~~

The [runner](run.py) generates a calendar per seed. Loss and admission
draws use separate SHA-256 inputs indexed by seed, frame and, where
applicable, site. A skipped transmission cannot change a later draw.
Each row of `pairs.csv` contains all three outcomes, hashes of the event
calendar, offered flags and ordered receipts, and the transmission
ledger. Case names encode patch, loss, bias, record capacity and daily
radio allowance in microjoules. For each policy the delay list gives
minutes in day order, with a dash for a miss. Blank p95 means no hits.
To inspect individual witnesses, call `generate`, then `transmit`, and
pass its receipts to `decisions.decide` as in `simulate`.
