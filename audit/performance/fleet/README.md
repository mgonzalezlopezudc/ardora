# What does a larger fleet cost?

Raising the queued records from two to twelve per active sender took
the four-link case from 233 to 1,273 events. Increasing the vessel
count from four to sixteen with the same four active links left both
event counts unchanged. The additional idle hosts still cost time to
initialize. For twelve records the integrated build took 0.89 CPU s
with four vessels and 1.25 CPU s with sixteen.

| Vessel and shore pairs | Active | Records each | Events | Peak bytes per sender | Baseline CPU s | Integrated CPU s |
|---:|---:|---:|---:|---:|---:|---:|
| 4 | 1 | 2 | 59 | 272 | 0.85 | 0.88 |
| 4 | 1 | 12 | 319 | 1,632 | 0.85 | 0.87 |
| 4 | 4 | 2 | 233 | 272 | 0.85 | 0.89 |
| 4 | 4 | 12 | 1,273 | 1,632 | 0.87 | 0.89 |
| 16 | 1 | 2 | 59 | 272 | 1.19 | 1.24 |
| 16 | 1 | 12 | 319 | 1,632 | 1.19 | 1.25 |
| 16 | 4 | 2 | 233 | 272 | 1.20 | 1.19 |
| 16 | 4 | 12 | 1,273 | 1,632 | 1.21 | 1.25 |

[Baseline samples](baseline.json) use the v0.1.0 simulator.
[Integrated samples](integrated.json) include the private-block and
waiting-policy changes. The benchmark uses identical plain bundles
on both builds. It tests the cost of retaining the existing workload
after adding the new features. It cannot estimate a private block's
processing cost or a waiting policy's decision overhead.

## Work and timing boundaries

Each vessel has its own shore endpoint, with a 1 Mbit/s PPP link and
1 ms propagation. All active senders have a UDP contact from 5 s up
to 9 s. Each eight-byte record queues two coded symbols as separate
bundles. The one-second pacing interval in the pilot admitted 24
bundles but submitted only four in that contact. The measured workload
uses 0.1 s spacing so all 24 fit. The harness checks every sender's
admissions and submissions and every receiver's delivery count, record
mask and reconstructed byte count. Both builds completed every record.

The clock covers one release process from launch through exit, including
NED loading, initialization and result writing. It excludes compilation
and offline analysis. One worker ran seed zero on an eight-thread Core
i7-4790 with Clang 21.1.8, OMNeT++ 6.5.0 and INET 4.8.0. Each cell has
one discarded warm-up and five measurements in alternating grid order.
The files retain library and input hashes, elapsed and CPU seconds,
peak resident memory in KiB, event counts and bundle-store peaks.
Library hashes identify local builds and can differ across build paths.

## When to investigate a change

Reject a comparison if the input hashes, declared host configuration,
mode or workload differ. Require identical events and storage before
comparing timings. Flag increases above the baseline median by more
than the larger of 10% and four baseline median absolute deviations.
This screening rule combines a practical floor with the observed
scatter. Five samples cannot establish a false-positive rate.

The two one-link, two-record cases triggered elapsed-time alerts.
With four vessels the median rose from 4.799 to 5.462 s and with
sixteen it rose from 4.050 to 7.173 s. Neither CPU time nor memory
crossed a threshold. Other simulations and builds were running on
the same host.

To check whether this replicated, [alternate the builds](alternate.py)
on the two flagged cases. The [paired runs](alternating.json) used the
same two library hashes, discarded one warm-up per cell and reversed
the order on each of six measured pairs. With four vessels the medians
were 3.555 s on the baseline and 3.222 s after integration. With sixteen
they were 4.820 s and 4.504 s. The new build was slower in three of
six pairs for each case. The alerts did not reproduce consistently.
The reversals rule out a confident speedup claim as well. Keep timing
advisory on shared runners.

For this repeat, use both built checkouts with identical benchmark
files and the same activated INET environment. The script selects the
two cases from the stored alerts.

~~~sh
python3 audit/performance/fleet/alternate.py "$baseline_tree" "$integrated_tree" "$work/repeat"
~~~

## Run a regression check

Build each revision in its own checkout with the same dependency
libraries. For a revision predating this benchmark, copy the unchanged
[scenario](../../../showcases/dtncollection/scaling) and
[driver](../../../tests/maritime/fleet_load.py) there. Activate each
checkout with its own environment. Use the same absolute work directory
for the two runs and fresh output subdirectories.

~~~sh
source ./setenv
work=$(mktemp -d)
python3 tests/maritime/fleet_load.py "$work/baseline"
# In the second checkout, keeping the same shell and work directory
source ./setenv
make check-fleet-load MODE=release OUTPUT="$work/current" BASELINE="$work/baseline/fleet.json"
~~~

The driver requires Linux and GNU time. Pass the driver both
`--baseline` and `--enforce` to exit unsuccessfully on a timing alert.
Scheduled and resilience runs save the measurements and publish the
summary for review. The [unit checks](../../../tests/maritime/test_fleet_load.py)
cover an injected slowdown, a single outlier, incompatible workloads
and incorrect deliveries.

## Keep hosted timings separate

The [v0.1.0 workflow](https://github.com/mgonzalezlopezudc/ardora/actions/runs/52607437398)
recorded the following [measurements](hosted.json), with the history
of unrelated runs omitted. ARDORA builds took 1.624 s in release and
2.726 s in debug. The native suite includes probe compilation, with
323 of 427 compiler calls hitting cache in each mode. Four workers ran
per batch. Release took 253.585 s elapsed, 989.188 CPU s and 315,136 KiB
peak resident memory. Debug took 246.886 s for the slower of two parallel
batches, 1,431.874 CPU s in total and 632,096 KiB for the larger peak.
The machines differed. Comparing these wall times as a build-mode
speedup would confound hardware, caching and parallelism.

The separate AIS and VDES offline replays took 0.144 and 0.079 s.
Use [the verification guide](../../../tests/maritime/performance.md)
to compare matching workloads as CI history accumulates.
