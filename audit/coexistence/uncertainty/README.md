# Choosing a satellite downlink with incomplete receiver feedback

**The predictive policy lost 53 of 6,912 terrestrial messages. All 53
belonged to the receiver omitted from feedback.** With both receivers
reporting, the same policy preserved every terrestrial delivery and saved
3.615 seconds per satellite request with ideal feedback. Delays, losses
and power errors on the reporting link reduced that saving to 0.711 seconds.

These are simulations of two moving terrestrial links under one satellite.
For a service that must protect an unknown receiver, exclusive pair A
remains the conservative choice. None of the sharing rules can detect
weakness at an unmonitored receiver from a strong neighbour's reports.

![The four measured policies trade lower satellite delay for more terrestrial losses. Predictive sharing sits between exclusive operation and recent-reception feedback.](frontier.svg)

Each policy faced 432 satellite requests and 6,912 terrestrial messages.
For a confirmed request we measured time from submission to application
receipt, including retries. Interruptions and expiry each cost the full
60-second cycle. This charge keeps a policy from improving its average
by dropping its slowest requests. The two failure columns count requests.

| Policy | Terrestrial losses | Interrupted | Expired | Charged delay | Seconds saved against A, 95% interval |
|---|---:|---:|---:|---:|---:|
| Exclusive A | 0 | 0 | 0 | 47.194 s | Reference |
| Predictive | 53 | 0 | 4 | 42.068 s | 5.126 [3.926, 6.222] |
| Feedback | 80 | 7 | 8 | 39.861 s | 7.333 [5.763, 8.578] |
| Fixed C | 188 | 0 | 12 | 31.016 s | 16.178 [12.799, 18.667] |

All four choices lie on the pooled empirical Pareto frontier. In this
sample, lowering either mean requires accepting a higher value of the
other. The [full table](frontier.csv) reports the frontier and uncertainty
separately for each reporting condition as well. With both receivers
monitored, predictive sharing matched A's terrestrial protection at lower
mean delay. Equal observed loss counts alone cannot establish equal risk.

The [individual trials](trials.csv) preserve the matched comparisons.
Group by seed, power profile and reporting condition before comparing
policies. Profiles 0, 1 and 2 use 2.7, 4.5 and 10 µW respectively.
Each row counts 48 offered terrestrial messages. Its `delay_s` is the
mean charged delay over the three satellite requests.

## Why the decision changed

The [earlier study](../README.md) set a 120 fW floor between two received
powers in a fixed geometry. This experiment retains that floor, 60 s report
lifetime and 3.125 W ceiling. Feedback requires a fresh strong reception
at every monitor and no fresh weak or failed attempt. Prediction adds one
check. Using the last two observations at each radio, it extrapolates any
decline in decibels through the age of the latest report and a further 30 s.
It credits no improvement and chooses A if either sample is missing or stale.
The horizon approximates the wait for the first burst. It is an engineering
choice with zero extra margin, independent of the holdout scores.

In trial 18 the second receiver measured 131.057 fW at 152.666 s and
128.827 fW at 155.706 s. Both exceeded the floor, so feedback permitted
C at 160 s and the satellite announced it at 182.398 s. A weaker 111.173 fW
sample arrived at 182.906 s. By then the receiver knew which fragment
size to expect, so the satellite interrupted the request at 185.598 s.
In matched trial 19 the declining trend led the predictor to choose A
at 160 s, before fragmentation.

| Monitors | Feedback transport | Feedback losses / 1,728 | Predictive losses / 1,728 | Predictive seconds saved against A |
|---|---|---:|---:|---:|
| Both | Ideal | 3 | 0 | 3.615 |
| Both | Impaired | 1 | 0 | 0.711 |
| First only | Ideal | 38 | 38 | 10.844 |
| First only | Impaired | 38 | 15 | 5.333 |

The last row warrants caution. Measurement errors can turn a steady link
into an apparent decline. With only the first radio reporting, the
predictor sent 30 shared bursts under impairment and 81 under ideal
feedback. Fewer bursts exposed the second receiver to less interference.
The satellite learned nothing about that receiver. The forecast also
assumes successive receptions at a radio describe a meaningful trend.
When several transmitters reach one monitor, their different powers can
masquerade as motion.

## How to interpret the holdout

The [native fixture](../../../showcases/vdes/feedback/Feedback.test)
places two autonomous sender–receiver pairs about 20 km apart on the same
upper data channel. Each sender offers 24 unacknowledged 17-byte messages
using a separate access stream. A −85 dBm detection threshold hides the
other transmitter and the satellite from the senders. Receivers use
−109 dBm. The first pair travels at 4 m/s, maintaining a 1 km separation
with 8 µW transmit power. In the second pair a 7 m/s receiver pulls away
from its 4 m/s sender, starting 600 m apart. We test 2.7, 4.5 and 10 µW
to span weak, declining and strong links. These are separate traffic
networks on one medium, without shore scheduling.

A fifth vessel receives 900-byte satellite requests submitted at 100,
160 and 220 s. The satellite follows a synthetic straight track at 300 m/s,
975 km above the local tangent plane. Elevation at the origin rises from
about 53° to 57° over 330 s. This isolates geometry effects without
claiming orbital dynamics. The fixed footprint checks use conservative
bounds of 1,145 km slant range and 52° elevation. Both links use the
modeled free-space channel and a vertical receiving dipole.

We cross the three power profiles with two monitor lists, two report
channels and four policies for each access seed from 811 through 822.
These seeds and trajectories are separate from the calibration fixture's
701–708. Impaired transport drops each report with probability 0.2.
Survivors receive independent uniform delays from 1 to 24 seconds and
signed errors from −1.5 to +1.5 dB. The delay variation permits overtaking.
Each feedback policy saw 5,184 observations across the experiment. Of
these, 564 reports were lost and 732 arrived out of order. Transport
draws use separate streams from terrestrial access. The impairment levels,
track and equal profile weights are sensitivity choices. This design
does not identify the individual effects of the three simultaneous
impairments or estimate their prevalence at sea.

The [checker](../../../showcases/vdes/feedback/analyze.py) matches every
message identity, transmit time, arrival interval and power across
policies. It checks free-space receiver powers and satellite burst
durations independently, reconstructs decision reasons from the complete
report window and matches transport samples between the two reactive
policies. Every missing terrestrial message overlapped shared RF at its
receiver. The denominator includes all offers because A delivered every
one. We average within each seed before using the
[paired bootstrap](../../../tests/maritime/paired_campaign.py) with
2,000 resamples of the 12 seed blocks. The 95% intervals are pointwise.
They quantify variation in simulated access and reporting, excluding
model uncertainty. A zero-width interval for a constant sample gives no
field guarantee. V55 remains partial.

## Verification

The first pilot assumed confirmation by 59 s. Trial 97 still had a retry
pending, so every policy now receives the same explicit 60 s request
lifetime. That request expired at 280 s. A 300 s pilot also left delayed
reports in flight, so the final run lasts 330 s without adding traffic.

On OMNeT++ 6.5.0 and INET 4.8.0, all 576 release runs reached the limit
in twelve batches of 48. We checked scalar run identities and analyzed
the combined event stream in run order. After a debug run stopped during
trial 497, we retained trials 0–479 and reran the last two batches.
All 576 debug trials reached 330 s. The two builds produced identical
traces of 90,940 events and identical per-trial results. The separate
policy test passed in both modes. Ten deliberate trace changes were rejected,
including a substituted forecast reason, a false decode and an early
expiry. The [reproduction guide](../../../showcases/vdes/feedback/README.md)
explains the signals, configuration and saved evidence.
