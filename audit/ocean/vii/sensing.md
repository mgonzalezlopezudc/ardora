# Which measurements justify an alarm?

**A second variable can distinguish a warm-water reading from the
specific multivariate change in this control.** The simulated front
raises temperature and turbidity while lowering salinity, dissolved
oxygen, pH and conductivity. The shared nuisance raises only temperature.
The detector knows the expected signs. The results depend on that
assumption and on a high signal-to-noise ratio.

## A one-day experiment at one-minute resolution

Across an 8 × 8 grid, two fronts start at minute 480 and move in opposite
directions for an hour. At minute 800 the entire grid warms by 1.65 °C
for 40 minutes. At minute 1,080 a local ten-minute pulse arrives. Four
seeds change only Gaussian measurement noise. Every row below uses
the same 12 event instances. Their geometry and timing repeat, so they
are unsuitable as independent field trials.

| Confirmation period | Neighbor requests | Rule | Events | Repeat warnings | Warnings outside events | Mean sensor energy per grid (J) |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 20 min | Off | Temperature | 8 | 4 | 28 | 3.45 |
| 20 min | On | Temperature | 8 | 4 | 20 | 4.35 |
| 20 min | Off | Fused | 12 | 4 | 0 | 2.54 |
| 20 min | On | Fused | 12 | 4 | 0 | 2.88 |
| 5 min | Off | Temperature | 12 | 8 | 32 | 10.75 |
| 5 min | On | Temperature | 12 | 8 | 32 | 10.90 |
| 5 min | Off | Fused | 12 | 8 | 0 | 4.06 |
| 5 min | On | Fused | 12 | 8 | 0 | 4.21 |

In the [per-seed results](fusion.csv), all four noise draws yield the
same counts for a given treatment. At 20 minutes, scheduled readings
can still catch the ten-minute event. Waking a sensor never postpones
a sample that is already due. An earlier pilot incorrectly replaced
the due time. The corrected control checks that an imminent scheduled
sample wins over a later requested one.

1. A 40 µJ temperature check runs every 20 minutes in normal or dormant
   state. A 1 °C local increase or rise since the last check triggers
   suspicion. Each optional 250 µJ broadcast reaches adjacent sites
   one minute later. A recipient pays 50 µJ once, combining simultaneous
   requests. There is no retransmission. An exhausted battery cannot
   authorize an action.
2. A full measurement costs 2.15 mJ. The confidence index counts the
   fraction of channels exceeding four noise standard deviations in the
   expected direction. Three of six channels suffice. The temperature
   comparison uses eight temperature noise standard deviations. This
   fraction is a support score, not a probability.
3. The first high reading is reported while confirming. A second enters
   active mode with one-minute observations. A low observation after
   the five-minute hold starts recovery. A quiet recovery measurement
   returns to a 120-minute period or a 240-minute dormant interval.
4. Each report costs 1 mJ. Two adjacent reports no more than five minutes
   apart corroborate a warning at the collector. Shore suppresses new
   warnings in a two-cell neighborhood for 60 minutes. The scorer then
   identifies events under either witness. Duplicate warnings count
   separately from unsupported warnings.

The [minute model](../../../showcases/observatoryvii/fusion.py) assumes
ideal local communication after the stated costs and delays. It omits
network queues and idle demand. The annual experiment uses a single
temperature signal with explicit transport and different timing. Do
not combine its energy and warning totals with this table.

## Seven single-variable controls

The [filter comparison](detectors.csv) applies all seven rules to each
of 4,423,680 synthetic readings from 30 days of seed 899. Every site is
read each slot, including failed sites, to isolate classification from
availability. Filters use nine readings for warm-up. These are counts
of individual high readings before any spatial alarm or queueing.

| Rule | Hits out of 1,440 affected readings | Flags on 4,422,240 background readings |
| --- | ---: | ---: |
| Clipped moving average | 1,440 | 885 |
| Rolling median | 1,440 | 885 |
| Median absolute deviation | 1,440 | 885 |
| Cumulative sum | 1,422 | 7,948 |
| Page–Hinkley | 926 | 401,916 |
| Rate of change | 720 | 884 |
| Adaptive deviation threshold | 1,440 | 885 |

The slope rule sees the leading edge and can miss the sustained patch.
The one-sided Page–Hinkley statistic here keeps a cumulative mean as
the field warms, with a 0.1 °C allowance and a 2 °C decision threshold.
This parameterization produces many background triggers. The table
compares these [specific implementations](../../../src/ardora/applications/observatoryvii/Sensor.h)
at fixed settings. It cannot rank all possible tunings.
