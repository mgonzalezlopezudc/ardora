# Askö field logs and acoustic receiver qualification

The Askö logs support a held-out comparison of measured link delivery.
They rule out direct calibration of ARDORA's selected JANUS packet error
model. All 52,116 confirmed baseline frames used packet version 3 and a
modem-reported duration of 550.208 ms. ARDORA's 64-bit JANUS PER profile
requires version 4 and a 1.100 s frame with 176 chips at 26/4160 s per
chip. The transmitter checks the version and the receiver checks the
frame phases before it uses the whole-frame mean signal-to-noise-and-
interference ratio (SNIR) to predict failure. [Recorded results](asko-results.json) ·
[Version constant](../../../src/ardora/linklayer/janus/JanusHeader.msg) ·
[Timing](../../../src/ardora/physicallayer/wireless/janus/JanusPhyProfile.h) ·
[Transmitter](../../../src/ardora/physicallayer/wireless/janus/JanusTransmitter.cc) ·
[Receiver](../../../src/ardora/physicallayer/wireless/acousticper/AcousticPerReceiver.cc).

The [JANUS v4 acquisition protocol and evidence checker](janus-field.md)
define the measurements and independent acquisitions needed for the
selected receiver and reproduce the U59 gate on a synthetic control.

The raw UnetStack logs cover four Baltic Sea deployments of Subnero
Silver Edition modems. The accompanying paper specifies their UTC
windows in Table 1 and documents the consensus packet layout. The logs
report a detector value on a receive-start notification and received
signal strength (RSSI) on decode and bad-frame notifications. Noise
values appear in the modem's boot tests. These measurements do not
give the mean SNIR over each offered frame or establish when the
receiver was able to listen. The raw archive stays with the publisher.
[Wengle, Strandell Erstorp and Lidström, Askö Field Experiment Data
2023-05, version 1](https://doi.org/10.17632/8sbvv443wk.1) ·
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) ·
[Wengle et al., 2024, §§2, 4 and 5](https://doi.org/10.1016/j.comnet.2024.110345).

Treating all four deployments as independent would leave at most two
holdout groups after the U59 60/40 split. Even if both contribute equally
to every SNIR bin, the prescribed simultaneous three-bin half-width is
1.094 on the probability scale, above the 0.10 requirement. The test
needs at least 240 equally weighted independent holdout groups per bin
even with zero residual. Accounting for repeated packets inside a
deployment cannot increase the number of independent groups.
[IV qualification procedure](../../../showcases/observatoryiv/CALIBRATION.md).

## Analysis design

Use the first verification deployment to estimate each directed link's
constant delivery probability and use the entire second verification
deployment for evaluation. Both used the same five locations and modem
configuration according to the paper. Keep each whole deployment together
and use the two later deployments for instrumentation and profile coverage
only, since their transmit power or protocol configuration changed. This
is a retrospective reproduction. The assignment was fixed before parsing
outcomes from the second deployment, but the publication's aggregate results
were already public.

Count an opinion-frame transmission only when the modem logs a valid
64-bit class-66, application-type-2 frame, its PHY transmission start
and a corresponding completion. Consume composed frames in their
logged order because the PHY can queue several compositions before
their start notifications. Match the two local modem start counters
within 1 ms. Pair a receiving PHY's decoded opinion
with the matching sender and complete application data block in the
same deployment. A receiver must have log coverage across the match
window. Use host timestamps at transmit and receive completion because
the devices boot independently and their modem counters have different
origins. Use an inclusive interval from 250 ms before to 1,500 ms after
transmit completion to allow clock skew, delivery and notification delay.
Require a unique match in both directions. Count ambiguity explicitly and
repeat with the wider −500 to +2,000 ms window as a sensitivity check.
These are matching windows and cannot establish propagation delays.
[UnetStack 3.4 physical-layer notifications](https://unetstack.net/javadoc/3.4/org/arl/unet/phy/package-summary.html).

For each in-coverage transmission to another modem, retain both
matched and unmatched transmissions in the delivery inventory. Report
how much assigning every ambiguous match to success or non-delivery would
change the result. Unmatched receives can still arise from clock skew,
repeated application data blocks, or unconfirmed transmit sequences.
The deployment 1 timing diagnostic found more than a second of apparent
clock offset or notification delay on some links. To check the identity
join independently, also count successful receives by sender address
and confirmed opinions by transmitter without assigning individual
receives. Use the common logging interval within each four-hour block
and vary both receive boundaries by up to five seconds. For the lower
delivery bound, add unresolved JANUS transmit starts and completions to
the denominator and shrink the receive window. An unpaired start and an
unpaired completion may describe the same frame, so this bound allows
both to contribute conservatively. For the upper bound, use
confirmed transmissions and expand the receive window. These are
diagnostic bounds conditional on the clock margin and log coverage.
The rate includes half-duplex effects and equipment faults. A bad-frame
notification lacks a transmitter identity and does not resolve the
detection status for an unreceived opinion.

Compare the directed-link probabilities from deployment 1 with a
single pooled probability fitted on the same deployment. On deployment 2
report the observed delivery proportions, prediction residuals and Brier
scores from both the uniquely matched outcomes and the sender counters.
Since each baseline uses a constant probability per link, the Brier score
depends on the number received and the number sent. Evaluate observed
variation across contiguous four-hour blocks of deployment 2 and report
the full range as a descriptive sensitivity check. Blocks from the same
deployment, links using the same transmitted frame and repeated frames on
the same link are dependent. The uncertainty calculation uses the most
optimistic number of independent deployments.
[U59 uncertainty bound](../../../showcases/observatoryiv/CALIBRATION.md).

## Held-out delivery comparison

Each confirmed broadcast contributes one opportunity for each other
modem with covering logs. The sender-counter calculation keeps the
unreceived opportunities in the denominator. The ranges account for
five seconds of boundary uncertainty and for frames whose transmit
log was incomplete. They describe the recorded deployments under
these rules.

| Deployment | Confirmed transmissions | Receiver opportunities | Decode notifications | Nominal unreceived | Nominal delivery | Clock and inventory range |
|---|---:|---:|---:|---:|---:|---:|
| 1, 8 May, fitting | 4,287 | 17,148 | 8,313 | 8,835 | 48.48% | 47.69–48.51% |
| 2, 9 May, holdout | 21,605 | 86,420 | 51,557 | 34,863 | 59.66% | 49.81–59.66% |

The second deployment's wider range reflects incomplete transmit
evidence. Modem 4 alone logged 4,060 JANUS transmit starts without a
matching completion in its full log. The paper reports that node 4
stopped sending at the beginning of the third cycle. Treating every
unresolved event as a possible additional transmission gives a
conservative lower bound. [Wengle et al., 2024, §7.1](https://doi.org/10.1016/j.comnet.2024.110345).

On the confirmed-opportunity denominator, the directed-link baseline
predicted 47.29% delivery across deployment 2, and the pooled baseline
predicted 48.48%. Observed delivery was 12.37 and 11.18 percentage points
higher, respectively. The Brier score, the mean squared error of the
delivery probability against a binary outcome, was 0.2919 for
directed links and 0.2532 for the pooled prediction. The pooled baseline
also had lower error in each of the six four-hour blocks. Observed
delivery across those blocks ranged from 39.32% to 80.03%. This
comparison tests transfer between two deployments at the same site
using nominal counts. Its uncertainty cannot be estimated from the
number of frames or directed links.

The per-frame join cannot support a comparable packet trace. With the
primary time window it identified 26,549 holdout decodes, marked 4,589
opportunities ambiguous and found no sender candidate for 20,961
receiver notifications. Widening the window identified 35,204 holdout
decodes, with 8,996 ambiguous opportunities and 8,456 notifications
without a candidate. The sender counters yield a more stable field
delivery comparison because they use the independently recorded
transmitter address and avoid assuming that identical opinion bytes
identify one particular broadcast.

## Reproduce the import

Use Python 3.11 or newer. The checker reads the 22 raw modem logs directly
from the published ZIP. It records SHA-256 digests of the archive and each
log. The download used for the results was 16,517,566 bytes with SHA-256
`89b7f2f24945a40b97e7482f3099cd8c7a7818e4660af2e8ee0ca72030c2b598`.

```sh
curl -fL 'https://data.mendeley.com/public-api/zip/8sbvv443wk/download/1' -o /tmp/asko-field.zip
python3 audit/ocean/calibration/check_asko.py /tmp/asko-field.zip > /tmp/asko-results.json
diff -u audit/ocean/calibration/asko-results.json /tmp/asko-results.json
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s audit/ocean/calibration -v
```

The controls check valid and corrupted CRCs, queued and incomplete modem
transmit events, a unique decode, ambiguous repeats, a non-delivery, a
receiver log ending before the match window, and the aggregate clock
and inventory bounds. The sender is encoded in the upper eight bits of the 34-bit
application data block. The published consensus-agent source confirms
the addressing, and the observed bytes and receive notifications supply
the data for the comparison. [Published consensus agent, pinned
revision](https://github.com/tuff-krister/janus-consensus/blob/7035c1c9e48e48ad5b72bef87ab6c1cd6eb18174/classes/ConsensusAgentWUW.groovy).

## Other sources screened

* The public ASUNA demonstration ZIP includes the small Berlin
  Multimodal and REP16 topology matrices and their acquisition guides.
  Their binary values describe directed link availability at sampling
  epochs. The Werbellin and Sesimbra guides describe EvoLogics S2C
  modems and one-second topology records. These records support network
  replay. U59 needs a JANUS offer ledger with the matching receiver's
  outcome and SNIR at each eligible attempt. [ASUNA archive and guides](https://sites.google.com/marsci.haifa.ac.il/asuna/) ·
  [Casari et al., §III](https://hdl.handle.net/20.500.12761/788).
* ACommSet documents OFDM channel estimates and received waveform
  captures from at-sea experiments. The publisher requires a signed
  release agreement and an access request. Its published description
  is available for screening. [ACommSet access and study](https://github.com/cpslab-rutgers/ACommSet).
