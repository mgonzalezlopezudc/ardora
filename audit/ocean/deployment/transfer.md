# Can acoustic availability forecasts transfer to another deployment?

**A previous flag transferred better than a pooled rate from the other
site, but both gave poor forecasts at 30 seconds.** In Sesimbra the
Werbellin state model reduced overall Brier error from 0.22177 to 0.06353.
Its error rose from 0.28027 to 0.56739 on the 127 epochs that were actually
available. In the other direction, a 30-second-old flag carried more
information than either fitted probability model. The same directed link
sometimes transferred across topologies within a campaign, where the model
had observations of that link from another topology.

[Campaign and topology scores](transfer-results.json) ·
[Directed link scores by time block](transfer-link-blocks.csv) ·
[Matched pair counts](transfer-pairs.csv) ·
[Within-topology holdout](README.md) ·
[Separate JANUS v4 evidence screen](../calibration/field-availability.md)

## Why the ranking changes when a link is actually available

![Paired dots show error on all targets and on available targets for each cross-campaign forecast. At Sesimbra low overall error often coincides with high error on the few available targets. At Werbellin the simple repeat-last forecast gives much lower errors than the models fitted at Sesimbra.](transfer-errors.png)

Brier score is the mean squared error between the forecast probability and
the binary target. The chart compares error on all targets with the same
error calculated on the subset whose availability flag is up. Predicting
zero on a link that is rarely available will have small average error over
all targets and maximal error on that subset. The subset score describes
behavior on opportunities. Use both outcomes when selecting forecasts for
the full target population.

| Forecast at 30 s | Lake → sea, all | Lake → sea, available | Sea → lake, all | Sea → lake, available |
|---|---:|---:|---:|---:|
| Pooled and unseen directed link | 0.22177 | 0.28027 | 0.46559 | 0.98934 |
| Separation group | 0.29612 | 0.28198 | 0.45751 | 0.97197 |
| Previous state | 0.06353 | 0.56739 | 0.45936 | 0.97606 |
| Separation and state | 0.19287 | 0.56641 | 0.44840 | 0.95243 |
| Repeat last flag | 0.01040 | 0.98425 | 0.25012 | 0.27602 |
| Always down | 0.00535 | 1.00000 | 0.47059 | 1.00000 |

At Sesimbra only 127 of 23,760 scored epochs were available. Of those,
120 were directed from node 1. At 30 seconds repeat-last anticipated two
of the 127. The previous-state forecast assigned the other 125 the lower
probability learned after a down flag, 0.241. That reduced error on most
unavailable targets and increased it on this rare set. At one second the
repeat-last reference recovered enough information to beat always-down on
all targets and reduced available-target error to 0.34646. The identical
target set at all four ages means that change reflects the age of the
past flag instead of a different set of available epochs.

For comparison, 7,793 of 16,560 Werbellin targets were available. The
Sesimbra-trained constant predicted 0.00535 everywhere. Adding previous
state lifted the average prediction only to 0.00959 at 30 seconds. In
Werbellin topology 3 the directed link 2→5 was available at every scored
epoch in the first block, and repeat-last got all 120 right. The fitted
probabilities based on Sesimbra stayed near zero in that same block.

## What the link identity and separation added

The geographic features failed to repair the shift between deployments.
Werbellin did not cover the issue-time separation bands above 1 km.
Sesimbra supplied 16,920 targets in those unsupported bands at the primary
age, so its score there defaults to the donor estimate. Even where range
was supported, the lake-trained range model spread high probabilities over
many down targets, averaging 0.531 across the sea holdout. The reverse
donor had support in every lake range band, but its fitted predictions
remained uniformly low. Results from other analyses of the same lake
trials also show substantial variation in packet success at similar
separations. [Morozs et al., §3.1 and Fig. 3](https://eprints.whiterose.ac.uk/id/eprint/219271/).

Within Werbellin, retaining the physical direction label helped in
some configurations. With topology 4 held out, a directed-link constant
reduced error from 0.26249 to 0.16268. The same method raised error on
topologies 1–3. The other topologies contained the same node
labels, but changes in placement, depth and neighbors can alter a link's
quality. These results explain why a per-link model can work over time in
[a single arrangement](README.md) and still transfer inconsistently when
the arrangement changes. They do not establish that any model should be
deployed at a new site without an appropriate validation campaign.

## Comparison design

Hold out Werbellin and Sesimbra in turn. Use each complete campaign as its
own fold, fitting every probability solely on the other campaign. Also
leave out each complete topology in turn within its campaign to test
forecasts for a familiar roster in a different arrangement. The topology
folds reuse devices, site and campaign, so they are secondary tests.

Use the documented EvoLogics 18–34 kHz channel and directed adjacency and
capability mask from the [release study](README.md). Partition each
individual topology into half-open 180 s pieces from its start. At each
horizon of 1, 5, 30 and 60 s, score the same target epochs, starting at
second 60 of each piece. Exclude pieces no longer than 60 s. No forecast
borrows an earlier flag from a previous piece or topology. For example,
the first target in a piece covering [180, 360) s is at 240 s for all four
horizons. The 1 s forecast uses the record at 239 s, and the 60 s forecast
uses the record at 180 s. The 30 s horizon remains the primary comparison. Forecast information consists of
the donor records and the receiver-pair features at forecast issue time.

Compare a pooled probability, a directed-link constant, a link-specific
separation group, a pooled previous-state forecast, and a previous-state
forecast for the separation group. The directed-link constant uses
campaign, transmitting node and receiving node as its key. A whole
campaign held out for scoring has unseen keys, and all those forecasts
fall back to the pooled value. The separation-group forecast can address a
new link without an ID match. Use horizontal separation at issue time in
bands bounded by 100, 500, 1,000, 2,000 and 4,000 m, assigning ties to the
upper band. Use the pooled component wherever the donor contains no
matching observations. Use 20 pseudo-observations toward the pooled fit
for link, separation and prior-state estimates. The combined forecast
uses the corresponding pooled previous-state estimate as shrinkage prior.
These are fixed engineering choices. Include repeat-last and always-down
references, and report Brier error over all targets and separately over
targets marked available. The archive was used in earlier descriptive
studies. These folds are retrospective and the two campaign predictions
reuse each other's calibration data. The June 2016 Werbellin and July
2016 Sesimbra dates also make the sea-to-lake fold a calendar reversal.
Both folds assess retrospective transfer and supply no population interval.

Werbellin's acquisition guide calls its positions UTM coordinates, but
the pinned `LocMat` arrays contain longitude and latitude in degrees near
13.71° E and 52.92° N. Digit values and published site coordinates agree
on the geographic representation. Convert that series with a spherical
Earth radius of 6,371,008.8 m. The Sesimbra arrays have projected metre
coordinates near 511 km easting and 4,234 km northing, so use their
planar differences within the published UTM frame. Ignore depth for both.
The lake records give zero in the third column even though the setup guide
describes submerged modems. These features approximate separation at
issue time and do not establish acoustic path length or propagation delay.
[ASUNA archive and acquisition guides](https://sites.google.com/marsci.haifa.ac.il/asuna/) ·
[Casari et al., §III](https://hdl.handle.net/20.500.12761/788).

The published availability flags can contain repeated estimates from the
same underlying modem observation, and their accessible times in a live
receiver were never measured here. Each link/block result therefore
counts epochs under the archive's replay semantics. It cannot be used as
an acoustic packet-error denominator, a direct measurement of receiver
acquisition time, or a measure of electrical energy. Sharing the same
nominal band also does not isolate a cause for the difference between the
lake and sea deployments.

## Reproduction

Run from the ARDORA root with Python 3.11 or newer. Offline scoring uses
only the standard library. The ASUNA archive reader used NumPy 2.3.5 and
SciPy 1.16.3, and the figure used Matplotlib 3.10.7. Download the original `TDMAsim_20190904.zip` from the ASUNA demonstration
files. The reader verifies the ZIP and both MAT member SHA-256 digests and
uses separately named topology arrays, continuing the release study's
resolution of the discrepancies in Sesimbra's combined availability array.
The output CSV stores counts by directed link, time block, horizon and
issue-time separation band. The two campaign holdouts each score the same
targets at every lag. Their 336 link-block rows per lag and the additional
336 within-campaign rows expose the distribution of scarce up epochs.

```sh
export PYTHONDONTWRITEBYTECODE=1
work=$(mktemp -d)
python3 -m audit.ocean.deployment.acoustic_transfer extract /path/to/TDMAsim_20190904.zip > "$work/transfer-pairs.csv"
cmp audit/ocean/deployment/transfer-pairs.csv "$work/transfer-pairs.csv"
python3 -S -m audit.ocean.deployment.acoustic_transfer score "$work/transfer-pairs.csv" > "$work/transfer-results.json"
cmp audit/ocean/deployment/transfer-results.json "$work/transfer-results.json"
python3 -S -m audit.ocean.deployment.acoustic_transfer blocks "$work/transfer-pairs.csv" > "$work/transfer-link-blocks.csv"
cmp audit/ocean/deployment/transfer-link-blocks.csv "$work/transfer-link-blocks.csv"
python3 -m audit.ocean.deployment.plot_acoustic_transfer "$work/transfer-results.json" "$work/transfer-errors.png"
python3 -m unittest discover -s audit/ocean/deployment -v
```

The raw replay reproduced every recorded cell and score. A separate
sample-by-sample calculation against the MAT files agreed on all counts
at 30 seconds. That calculation used PROJ's WGS84 inverse geodesic for
Werbellin and reproduced the same separation bands as the spherical
calculation. Distances at the forecast issue times ranged from about
42–821 m in Werbellin and 44–3,779 m in Sesimbra. The controls also checked
unseen directed IDs and unsupported separation bands, half-open time
pieces, exact issue-time lookup and fit isolation from held-out labels.
The v0.1.0 [reference replay](../../reference/README.md) still checks its
11 pinned artifacts and its original probability forecasts.
