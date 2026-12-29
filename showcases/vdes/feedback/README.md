# Reproduce the moving-receiver comparison

The [study and measured frontiers](../../../audit/coexistence/uncertainty/README.md)
compare four satellite downlink choices on identical terrestrial workloads.
From the repository root, activate the [matched build](../../../COMPATIBILITY.md)
and run the native fixtures. The study generates its network in an isolated
directory and needs the existing VDE socket probe from the test suite.

```bash
source ./setenv
work=$(mktemp -d)
study=showcases/vdes/feedback
MODE=release ARDORA_FEEDBACK_OUTPUT="$work/release" tests/run-test \
    "$study/FeedbackPolicy.test" "$study/Feedback.test"
python3 "$study/analyze.py" "$work/release/trace.events" > "$work/replay.json"
cmp "$work/release/summary.json" "$work/replay.json"
cmp "$work/release/frontier.csv" audit/coexistence/uncertainty/frontier.csv
cmp "$work/release/trials.csv" audit/coexistence/uncertainty/trials.csv
python3 "$study/frontier.py" "$work/release/frontier.csv"
```

The optional output path must be absolute and new. The checker writes
the events, one row per trial in `runs.json` and `trials.csv`, interval estimates in
`summary.json` and the Pareto table. CSV loss is a fraction. The graph
expresses it as a percentage. Use `MODE=debug` with a fresh output path
to repeat in debug mode. The reference release trace contains 90,940
event lines with SHA-256
`58e61066c573f6361325b4d5cd48270a030679587f6a656a4d0bffaa09a112b7`.

## Change the policy

The [MAC parameters](../../../src/ardora/linklayer/vdes/sat/VdeSatMac.ned)
select `exclusive`, `fixed`, `feedback` or `predictive`. The default follows
the original `adaptiveSharedDownlink` switch, selecting feedback when
true and fixed otherwise. The existing band preference, map, reservations,
power ceiling and flux mask still apply. Keep transmit power and footprint
bounds fixed through a run because the MAC evaluates them at initialization.
A report-based policy requires a positive power ceiling. The following
example assumes compatible sharing ports and two terrestrial receivers.

```ini
*.satellite.satMac.downlinkPolicy = "predictive"
*.satellite.satMac.transmitPower = 3.125W
*.satellite.satMac.sharedDownlinkPowerLimit = 3.125W
*.satellite.satMac.minimumTerrestrialSignalPower = 120e-15W
*.satellite.satMac.terrestrialReportLifetime = 60s
*.satellite.satMac.monitoredTerrestrialRadios = "^.^.vessel[2].terRadio.receiver[3] ^.^.vessel[4].terRadio.receiver[3]"
*.satellite.satMac.predictionHorizon = 30s
*.satellite.satMac.predictionMarginDb = 0
```

For a new rule, implement [VdeSatDownlinkPolicy](../../../src/ardora/linklayer/vdes/sat/VdeSatDownlinkPolicy.h),
use `Register_Class` and set `downlinkPolicy` to the qualified class name.
The [isolated test](FeedbackPolicy.test) demonstrates this path. The rule
receives only delivered history and decision parameters. The MAC owns
scheduling, grant replacement, fragmentation and interruption after a
shared grant. The observation path uses completed radio attempts. An
aborted or undetected frame supplies no sample.

Transport defaults to instantaneous, lossless and accurate. To reproduce
the impaired channel, reserve six RNGs and use streams 3–5 as in the
[study](Feedback.test). The volatile expressions sample each surviving
report. Reports age from reception completion, including transit time.
A delayed veto remains effective until that observation expires, while
a late success cannot replace a newer sample. Stop and crash clear the
history and cancel any pending delivery.

```ini
num-rngs = 6
*.satellite.satMac.reportDelay = uniform(1s, 24s, 3)
*.satellite.satMac.reportLossProbability = 0.2
*.satellite.satMac.reportRng = 4
*.satellite.satMac.reportPowerErrorDb = uniform(-1.5, 1.5, 5)
```

## Observe a decision

The [probe](FeedbackProbe.h) listens to two string signals. A
`terrestrialReport` identifies observation, loss, delivery or reordering
with the radio, sample time, desired signal power and decode outcome in
its details. A `downlinkDecision` carries a reason such as `silent`,
`stale`, `weak` or `forecastRisk`. Its details identify the request,
stage, permission and any blocking radio. Checks can occur at submission,
allocation, grant, burst and retry. A permission does not establish that RF was
sent. Use the actual medium events in the trace for overlap and interference.

For scalar and vector inspection, enable satellite statistics above the
fixture's recording catchall. The recorded `downlinkSharingPermitted`
mean is a fraction of checks. The `feedbackAge` statistic gives the
oldest of the latest received observations, and is absent while any
monitor is silent. `feedbackConfidence` measures the smallest remaining
fraction of report lifetime, zero for missing or expired observations.
It measures freshness alone. Even a fresh report can veto sharing.
The burst-duration sums give admitted airtime separately on C and A.
