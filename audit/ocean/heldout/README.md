# Held-out underwater link evidence

**Lake-trained availability probabilities can fail to transfer even in the
same modem band.** At a forecast age of 30 seconds, the lake-trained model
predicted 73.8% availability after an up flag. Sesimbra recorded 2.7%. The Askö logs independently constrain legacy host notification timing.
A field-qualified JANUS v4 packet-error or modem energy profile remains open.

[ASUNA pair counts](asuna-pairs.csv) · [Availability scores](asuna-results.json) ·
[Askö notification results](asko-timing.json)

## An up flag ages differently at the two sites

![Two line charts compare link availability after an up flag and probability error by observation age. Sesimbra availability falls from 65% at one second to 3% at 30 seconds, while the Werbellin fit remains near 74% at 30 seconds.](availability.png)

The shaded column marks the 30-second primary comparison. Werbellin and
Sesimbra used the same nominal 18–34 kHz modem band, but the campaign guides
describe different equipment deployments, protocols and payload sizes. The
comparison therefore measures transfer across whole campaigns. It cannot
isolate salinity, movement, environment or protocol effects. ASUNA derives
the published one-second flags from modem logs. A flag is the archive's
estimated link state at that epoch. Consecutive flags may reflect one
underlying observation, especially in the lake experiment, whose documented
transmission interval exceeded five seconds. [ASUNA archive and campaign guides](https://sites.google.com/marsci.haifa.ac.il/asuna/) ·
[Casari et al., §III and Table I](https://hdl.handle.net/20.500.12761/788).

| Past flag, age 30 s | Lake forecast | Sea availability | Sea available pairs | Sea pairs |
|---|---:|---:|---:|---:|
| Down | 23.51% | 0.48% | 171 | 35,303 |
| Up | 73.83% | 2.72% | 5 | 184 |
| Any | 46.60% pooled forecast | 0.50% | 176 | 35,487 |

Suppose a scheduler can see the archive's last up flag for one directed
link. For every 100 matching observations of a 30-second-old up flag, the
lake fit would imply about 74 available later epochs. In Sesimbra only
five of 184 were available. Conditioning improved the Brier score from
0.21751 to 0.06031, but the simpler repeat-last forecast scored 0.00986.
An always-down reference added after inspecting the extreme class imbalance
scored 0.00496. It anticipates none of the 176 available targets. Repeating
the last flag after one second did beat the always-down reference, with
scores of 0.00369 and 0.00521. That contrast shows why both the age of an
observation and the intended use of a forecast matter. The study assumes
access to the retrospective archive flag at its stated epoch. It does not
establish that a running modem can observe those flags at that time.

The publisher's separate Sesimbra topology arrays differ from its combined
array in 112 flags, across topologies 2 and 3. The primary study uses the
separate arrays and keeps segment boundaries intact. Repeating with the
combined array cut at the same boundaries changes the 5-second score
slightly and reproduces the primary report exactly. Including all
technology-capable links, irrespective of adjacency, lowered the main
conditioned score to 0.01486. It still lagged repeat-last at 0.00740 and
always-down at 0.00372 on that larger denominator. The 35,487 primary pairs
share epochs, links, transmitters and one sea campaign. Report these scores
as a descriptive comparison. We have one holdout campaign for independent
transfer and no population confidence interval.

## What the actual modem recorded

The Askö verification runs separate a modem's reported receive duration
from the interval between a host's receive-start and outcome notifications.
Both notifications carry the same receive-start counter in modem time to
within 1 µs on every paired record. Subtracting their host log timestamps
instead measures elapsed host notification time. The labels include every
JANUS receive outcome parsed in the verification windows, including packets
carrying applications other than the previously studied opinion frames.

| Campaign | Paired notifications | Starts without unique outcome | Outcomes without start | Reported duration | Host median | Host p95, decode / bad |
|---|---:|---:|---:|---:|---:|---:|
| First verification | 13,170 | 2 | 0 | 550.000 ms | 472 ms | 483 / 484 ms |
| Second verification | 71,304 | 199 | 199 | 550.000 ms | 472 ms | 486 / 486 ms |

All 199 unmatched completions in the second verification came from
modem 4, including 181 bad-frame and 18 decode notifications. Their nearest
recorded start counter was more than 10 ms away, so small changes to the
10 µs tolerance would not recover them. The diagnostic leaves these
completions out of the elapsed-time distribution.

For example, the detector may issue a start notification after the acoustic
start, so a 472 ms host interval can coexist with a 550 ms receive-duration
field. These logs lack a shared acoustic arrival reference, so they cannot
locate the detector decision relative to the first arrival or quantify the
separate recording and processing latencies. The second verification's
successful decodes ranged from 230 to 720 ms on the host clock. A usable
acoustic timing study needs independently synchronized source and receiver
samples, calibrated timestamp uncertainty, and observation windows covering
missed detections. [Askö raw logs](https://doi.org/10.17632/8sbvv443wk.1) ·
[Verification deployment and version checks](../calibration/README.md).

## Qualification decision

| Claim | What the recordings establish | Required evidence |
|---|---|---|
| Conditional JANUS v4 PER | ASUNA provides a link-availability replay for EvoLogics S2C. Askö offers are version 3 and the transmitter reports 550.208 ms. Neither collection supplies the eligible-attempt denominator or a whole-frame mean SNIR for the ARDORA v4 receiver. | Verify 64-bit v4 Band A at 1.100 s, record comparable SNIR and eligibility for every offered receiver window including misses, and meet the independent-group holdout and residual bounds. [ANEP-87 A v2 catalog](../../../doc/project/evidence/standard/nato/anep-87-a-v2/catalog.md) · [Field acquisition protocol](../calibration/janus-field.md). |
| Acquisition and timing | Askö bounds notification spacing on matched v3 detection events. ASUNA gives epoch-level topology state. | Measure independent first arrival, preamble detection, decode completion and synchronized listening windows, including no detection and false starts. Use the same profile at both ends. |
| Electrical energy | The public archive fields contain no synchronized supply-current or voltage trace. Receive duration or the gap between notifications alone cannot yield electrical joules. | Integrate measured supply voltage times current over radio transitions, listening, transmit, decode and idle intervals, including failed attempts. Use repeated meter traces on the exact hardware and check against the [state-power accounting fixture](../../../doc/project/evidence/model/acoustic/modem-profile-qualification.md). |

## Comparison design

Use the ASUNA archive's Werbellin Lake deployments for fitting and reserve
all three Sesimbra topologies for one cross-campaign test. Restrict both
campaigns to the EvoLogics 18–34 kHz channel. Evaluate the archive's sampled,
directed availability flags in five Werbellin and three Sesimbra recording
segments. Count only distinct endpoints capable of the selected technology
throughout a compared span and require an eligible link in the exported
adjacency matrix throughout that span. Do not pair epochs across topology
boundaries. Check the source matrices and archive identities before scoring.

For each age, use pairs of a past flag and its future target. Fit one pooled
constant for the target and a second model with one probability for each past
flag value. Compare with a binary repeat-last forecast on the same pairs.
Use 30 s as the primary age to reduce the influence of consecutive copies of
one observation and report 1, 5 and 60 s as sensitivity ages without choosing
a winner based on those ages. Compare models by Brier score, the mean squared
error of a probability forecast for a binary outcome. Preserve the full
four-cell contingency table for every topology and age. Evaluate each
session and the combined holdout, weighting by the number of comparable
pairs. Site assignments and age choices precede this extraction. The archive
and prior aggregate findings were already public, and the evaluation is a
retrospective holdout with one held-out campaign.

The archive's adjacency mask defines the primary comparison. Inspection of
its structural fields found 1,009 positive LF values outside that mask in
Werbellin's first two topologies. Score all technology-capable ordered pairs
as a separate mask sensitivity because adjacency and the availability matrix
serve different roles in the publisher's replay. Some zeros outside adjacency
can represent structurally absent links rather than failed observations.

For the Askö timing diagnostic, use the two verification windows from the
existing study, and pair each local receive-start notification with a decode
or bad-frame notification from the same receiver. Require one candidate in
both directions, within 10 µs of the local hardware receive-start counter and
0 to 2,000 ms of elapsed time between host notifications. Choose those
margins from the counter resolution and the approximately 550 ms legacy
waveform. Report unmatched starts, unmatched completions and ambiguous
completions. This diagnostic separates logged detector-to-outcome delay from
on-air timing, propagation and packets with no detector notification.

## Reproduce the results

Download the demonstration archive `TDMAsim_20190904.zip` from the ASUNA
publisher and use the Askö v1 ZIP from the existing calibration study. Both
analyses verify the original ZIP digest. The repository ships aggregate
counts and scores. The raw recordings stay with their publishers. Use
Python 3.11 or later with NumPy and SciPy for MAT-file extraction and
Matplotlib for the figure. The reported run used NumPy 2.3.5, SciPy 1.16.3
and Matplotlib 3.10.7.

```sh
export PYTHONDONTWRITEBYTECODE=1
work=$(mktemp -d)
python3 audit/ocean/heldout/asuna.py extract /path/to/TDMAsim_20190904.zip > "$work/asuna-pairs.csv"
diff -u audit/ocean/heldout/asuna-pairs.csv "$work/asuna-pairs.csv"
python3 audit/ocean/heldout/asuna.py score "$work/asuna-pairs.csv" > "$work/asuna-results.json"
diff -u audit/ocean/heldout/asuna-results.json "$work/asuna-results.json"
python3 audit/ocean/heldout/askotiming.py /path/to/asko-field.zip > "$work/asko-timing.json"
diff -u audit/ocean/heldout/asko-timing.json "$work/asko-timing.json"
python3 audit/ocean/heldout/plot.py "$work/asuna-results.json" "$work/availability.png"
python3 -m unittest discover -s audit/ocean/heldout -v
```

The network-free tests regenerate the report from measured counts, check
known probability and Brier values, reject missing or duplicate rows and
invalid denominators, and exercise ambiguous receiver matches. NumPy enables
the additional extraction control for directed eligibility and segment
boundaries. Original MAT and log extraction is a separate raw-data replay.
