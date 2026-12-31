# Forecasting acoustic availability within a recorded deployment

**At Werbellin Lake, which link you used mattered more than its last flag
at a 30-second horizon.** Fitting a constant per link cut Brier score from
0.23946 to 0.14327. Adding the previous flag brought it to 0.14249, but
raised error when every horizon used the same target epochs. The Sesimbra
records were almost always down, and conditioning on the previous flag
added little beyond one second. These are chronological validation results
for the two recorded campaigns. Compatible JANUS v4 receiver measurements
remain unavailable for qualification.

[Forecast scores by site, topology and time block](acoustic-results.json) ·
[Directed-link pair counts](acoustic-pairs.csv) ·
[Earlier transfer test between campaigns](../heldout/README.md) ·
[Separate simulated fleet study](../deployment.md)

## Why a pooled series makes old flags look useful

![Four panels show how correlation and forecasting gains change with age in Werbellin and Sesimbra. Werbellin's 30-second pooled correlation exceeds 0.5 but falls near zero within links. The gains from adding a past flag are mostly concentrated at one and five seconds.](acoustic-forecast.png)

The 30-second column is shaded. On the right, a positive gain means adding
the past flag reduced Brier score relative to a constant forecast for the
same link. Each Werbellin topology has some links that are usually up and
others that are usually down. Imagine two links that never change, one up
and one down. The earlier and later flags always agree when pooled, even
though a recent observation adds no information if you already know which
link you are using. The measured lake records show this effect at longer
ages. At 30 seconds the pooled correlation was 0.525. It fell to 0.025
within directed links and −0.020 after also removing each three-minute
piece's average. A near-zero or slightly negative centered value at this
age supplies little evidence for a useful lag predictor. Short pieces,
shared observations and time-varying conditions can affect the centered
correlation, so its sign is descriptive.

At one second, Werbellin's within-link-and-piece correlation was 0.629
and Sesimbra's was 0.642. At five seconds they had fallen to 0.293 and
0.015. The archive reports a one-second state estimate derived from modem
logs. It can repeat an underlying observation across several epochs. This
is temporal dependence of the published flags, with no inference about
independent packet errors or the probability that a radio retry will succeed.
[ASUNA archive and guides](https://sites.google.com/marsci.haifa.ac.il/asuna/) ·
[Casari et al., §III and Table I](https://hdl.handle.net/20.500.12761/788).

## How well did a local fit predict the later recording?

| Campaign and target selection, 30 s | Available / pairs | Pooled constant | Link constant | Link and past state | Repeat last | Always down |
|---|---:|---:|---:|---:|---:|---:|
| Werbellin, all eligible pairs | 3,956 / 8,280 | 0.23946 | 0.14327 | 0.14249 | 0.23659 | 0.47778 |
| Werbellin, common target epochs | 2,646 / 5,520 | 0.24217 | 0.15143 | 0.15647 | 0.23949 | 0.47935 |
| Sesimbra, all eligible pairs | 34 / 13,293 | 0.002567 | 0.002588 | 0.002592 | 0.004589 | 0.002558 |
| Sesimbra, common target epochs | 23 / 10,449 | 0.002218 | 0.002247 | 0.002251 | 0.003924 | 0.002201 |

Brier score is the mean squared error of a probability forecast for a
binary outcome. The 30-second model with recent state earned a small
aggregate advantage at Werbellin but improved only four of ten later
pieces. The worst piece increased error by 0.01371 and the best reduced
it by 0.01738. When all lags used the same target epochs, the advantage
reversed. By contrast, the link-specific constant still reduced the error
by more than 37% relative to the pooled constant on both selections.
The lake result supports learning which links tend to be usable on this
recording. The evidence for using a 30-second-old flag is weak.

At Sesimbra just one of 29 up flags was followed by another up flag
30 seconds later. Predicting down for every target had the smallest sea
error at that age and never indicated any of the 34 available targets.
There was more information at one second, with 31 up targets after 47
up flags. Repeat-last scored 0.002009, and the fitted state model scored
0.002077 compared with 0.002954 for the link constant. The same-target
sensitivity preserved the one-second advantage over the link constant at
both sites. It changed which of repeat-last and link-and-state scored best
at Werbellin, so the one-second ordering is sensitive to target selection.

## Analysis design

Use the ASUNA EvoLogics 18–34 kHz series from Werbellin and Sesimbra, as
in the [earlier campaign transfer comparison](../heldout/README.md). Use
its directed adjacency and technology mask and individual topology arrays.
For each recording segment independently, fit on the first half, omit the
next 60 s and evaluate the final part in contiguous pieces of at most 180 s.
A past flag and future target must both lie in the same piece. Keep the
last short piece if it can supply a pair. This conservative alignment
excludes a further margin around reporting boundaries and gives paired
models identical targets. Score 30 s as the primary horizon and 1, 5 and
60 s as sensitivity ages without tuning the model against the later flags.

At each age compare three local probability estimates. The pooled constant
fits the target availability across all directed links in the first half.
The link constant shrinks the link's mean toward the pooled fit with 20
pseudo-observations. The state-conditioned forecast shrinks each link's
availability after up and down toward that link constant with another 20
pseudo-observations. This keeps empty or rare conditioning cells usable.
The fixed strength of 20 is an engineering choice for this retrospective
study. Fit every probability only on the first half, with the archived past
flag supplied at prediction time. Compare all three with repeat-last and
always-down on the exact same targets. Use Brier score and retain observed
availability rates and counts so low scores from sparse positives are visible.

Characterize temporal correlation at each age in the held-out pieces. Report
pooled correlation, correlation after centering past and future flags per
directed link, and correlation after centering per link and piece. The centered calculation
asks whether earlier state and later state co-vary even after removing each
link-piece's average. Long-lived differences among links can otherwise look
like temporal memory when the links are pooled. No interval treats overlapping
epochs, links or pieces from a campaign as independent deployments.

The first Werbellin topology makes the boundary concrete. The fit sees
epochs in [0, 300) s, the gap omits [300, 360) s, and the later pieces
cover [360, 540) and [540, 600) s. At 30 seconds the first scored pair in
the first piece uses the observation at 360 s and the target at 390 s.
A block never borrows a past flag from the fit, gap or preceding piece.
The archived past flag is assumed available at the time of forecast. The
archives were already seen in the earlier cross-campaign study, so these
fixed splits produce a retrospective holdout. The test pieces share one
physical deployment and cannot establish generalization to a future
campaign. Their paired score variation is descriptive.

Longer forecast ages remove more target epochs near the start of each
piece. As a sensitivity check added after the initial scoring, restrict
all ages to the targets with 60 seconds of prior coverage in the same
piece. Apply the same restriction to the fit so target sets are identical
at all ages in both parts. The sensitivity still uses only past flags for
forecasting. It can change the small 30-second result because it places
less weight on short pieces and early targets. It cannot provide another
independent deployment.

## What the recording inventory can validate for JANUS

ARDORA's receiver binds to Band A at 11,520 Hz center and 4,160 Hz
bandwidth. It models the 64-bit packet version 4 baseline with 32
preamble and 144 data chips at 6.25 ms per chip, totaling 1.100 s. A
conditional packet-error comparison must establish exact frame identity,
receiver eligibility from listening state and signal power, and the same
whole-frame mean SNIR for missed detections as well as decoded frames.
Acquisition timing separately needs a common clock or a verified clock
correction for independently known acoustic arrival. [ANEP-87 A v2 Band A profile](../../../doc/project/evidence/standard/nato/anep-87-a-v2/catalog.md) ·
[ARDORA acquisition gate](../calibration/janus-field.md).

| Evidence checked | Disposition for a v4 timing and PER comparison |
|---|---|
| Local Askö raw-log ZIP, DOI version 1 | The full qualification import identifies 52,116 confirmed version-3 frames at 550.208 ms transmitter-reported duration. The [same-receiver timing comparison](../heldout/README.md#what-the-actual-modem-recorded) separates notification spacing from the nominal receive duration. It lacks an independent arrival clock, receiver-wide listening evidence and whole-frame SNIR for undetected transmissions. These logs support legacy field delivery and notification timing. [Archive](https://doi.org/10.17632/8sbvv443wk.1). |
| Local ASUNA original MAT files | The selected Werbellin and Sesimbra records are EvoLogics S2C topology flags, with an availability epoch rather than a matched emitted JANUS frame and receiver outcome. The analysis above evaluates short-term forecasting of that state. It supplies no eligible-attempt inventory or physical timing observation. [Source matrices and guides](https://sites.google.com/marsci.haifa.ac.il/asuna/). |
| Austevoll SODAC MF source and receiver inventory | The descriptor lists one 1.100 s `JANUS-MF.wav` at 96 kHz per cycle, two receiver hydrophones and 80 cycles. DataPort requires an IEEE login for the transmit and received WAV bundles. The public descriptor leaves the actual packet version, bytes and received outcomes unverified. It also reports an MF sender frequency offset equivalent to approximately 0.4 m/s of apparent Doppler. An authorized raw copy could support independent profile inspection, detector timing and receiver replay after clock calibration. [Descriptor, cyclic schedule, Table V and note 7](https://doi.org/10.1109/IEEEDATA.2025.3577998) · [DataPort file inventory and access](https://ieee-dataport.org/open-access/sfi-smart-ocean-dataset-underwater-acoustic-communications). |
| Open Green channel file derived from SODAC | The published subset provides 6 kHz channel estimates from repeated probe transmissions on one hydrophone. Those estimates permit channel replay and do not supply the 11.52 kHz transmit reference or paired JANUS outcomes. That also rules out substituting the public derivative for the login-gated MF recordings. [Green channel record](https://uwa-channels.github.io/channels/green/). |
| Published La Spezia sea trials and Lehigh fast-mode tests | The La Spezia paper's JANUS settings use 16-byte transmissions and 10 or 28 kHz settings, which differ from the selected baseline. The Lehigh fast-mode trials use different test configurations for the baseline and cargo, including measured bands outside the 4.16 kHz binding. Transfer requires matched waveform and offer evidence. [La Spezia, Table 2 and data statement](https://www.mdpi.com/2079-9292/15/2/358) · [Lehigh field study](https://par.nsf.gov/servlets/purl/10430268) · [Lehigh test configurations, Table 3.3](https://preserve.lehigh.edu/system/files/derivatives/coverpage/394844.pdf#page=57). |

SODAC could still fall short after file access and waveform verification.
The two receiver captures of one transmission belong to the same group.
Even granting one independent group per cycle, a 40% holdout yields at
most 32 groups and 64 receiver observations, below the initial requirement
of 30 attempts in each of three bins. The most optimistic simultaneous
three-bin half-width is `sqrt(log(120)/(2*32)) = 0.274`, which exceeds the
0.10 equivalence tolerance before including any model residual. The actual
campaign was one overnight recording, so treating cycles as independently
replicated deployments would need supporting evidence. Extend acquisition
across independent deployments and preserve the matched offer and receive
ledger to close that gap. Keep supply voltage, current and radio state
traces separate when measuring electrical energy.

## Reproduction

Use Python 3.11 or newer. Local scoring and its controls use the standard
library. Reading the original ASUNA ZIP requires NumPy and SciPy, and
rendering the figure requires Matplotlib. The archive and both MAT files
are checked against the pinned digests from the earlier study. The scored
CSV stores four contingency counts per direction, time piece and age.
Original captures remain with the publisher.

```sh
export PYTHONDONTWRITEBYTECODE=1
work=$(mktemp -d)
python3 -m audit.ocean.deployment.acoustic_forecast extract /path/to/TDMAsim_20190904.zip > "$work/acoustic-pairs.csv"
diff -u audit/ocean/deployment/acoustic-pairs.csv "$work/acoustic-pairs.csv"
python3 -m audit.ocean.deployment.acoustic_forecast score "$work/acoustic-pairs.csv" > "$work/acoustic-results.json"
diff -u audit/ocean/deployment/acoustic-results.json "$work/acoustic-results.json"
python3 -m audit.ocean.deployment.plot_acoustic_forecast "$work/acoustic-results.json" "$work/acoustic-forecast.png"
python3 -m unittest discover -s audit/ocean/deployment -v
```

The network-free controls cover model probabilities and empty past-state
support, pooled correlation caused by link differences, missing and
duplicate inventory, fit boundaries, matched target support and regeneration
of the recorded report. The optional NumPy control exercises extraction
through both the embargo interval and a boundary between scoring pieces.
