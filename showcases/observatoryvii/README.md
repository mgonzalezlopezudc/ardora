# Observatory VII · how soon can a moving patch be confirmed?

An underwater instrument may still have power and a working link when
a warning fails. One neighbor's report can simply arrive too late.
Start with [the diagnosis](../../audit/ocean/vii/attribution/README.md),
then compare [the annual results](../../audit/ocean/vii/README.md).
The [offline explorer](doc/explorer.html) follows an instrument, a
collector, an earlier miss and a separate native packet reaching shore.

[![Fusion campaign replay](doc/replay/optical.png)](doc/replay/replay.mp4)

[Watch the 36-second replay](doc/replay/replay.mp4) or
[open it in Qtenv](doc/replay/README.md). The film uses the archived
decisions from one sector on day 100. The line between the sensor and
vehicle identifies the medium used for a recorded attempt.

## Follow one observation

A sector covers an 8 × 8 grid. Each field sample sees temperature,
instrument error and occasional spikes. The annual detector has no access
to patch identity. It reacts to measurements. The environmental generator
also writes an event list used by the scorer, and selects a sector for
visualization after the experiment design is fixed.

~~~mermaid
flowchart LR
    S[Sensor] -->|sample and queue| R[Acoustic, optical or magnetic attempt]
    R -->|receipt| V[Collector]
    V -->|accepted record| G[Buoy service queue]
    G -->|VDE or satellite capacity| H[Shore]
    H -->|local deviation| P[Adjacent witnesses]
    P -->|warning| A[Scorer]
    T[Hidden event list] --> A
~~~

Each annual slot spans 20 minutes. The scorer processes shore deliveries
in queue order, remembers each site's latest high acquisition and checks
for an adjacent high site in the same sector. Both acquisitions must be
at most two slots old at slot end. A warning starts a six-slot cooldown.
The first warning with a witness inside the patch, in the correct sector
and within twelve slots of onset, earns one hit. An unmatched warning
can be a repeat. The final slot end is excluded. Map freshness uses the
latest delivered acquisition, including ordinary readings, with a
12-slot limit. Run time starts at day zero with no discarded warm-up.

## What changes between policies?

| Policy | Addition to the previous row |
|---|---|
| P0 | Reuse VI managed multimodal transport and the fixed 17 °C alarm. |
| P1 | At shore, learn the local one-day clipped moving average from delivered temperatures and flag rises of at least 1 °C. |
| P2 | Inspect a noisy local proxy every slot. Escalate from a rise of 1.2 °C and retain state across confirmation and recovery. Charge new sensing and electrical costs. |
| P3 | Broadcast to adjacent sites on suspicion. Suppress duplicate requests within the slot and sample awake neighbors if they have energy. |
| P4 | The collector recognizes adjacent high flags received together for the same acquisition time. For a corroborated record shore lowers the required rise from 1 to 0.8 °C. |
| P5 | Admit high observations first, let them preempt routine retries and order queued observations by deadline. |
| P6 | Rank available links by modeled energy, latency, success, prior failure and backlog. Defer selected routine attempts for a scheduled close pass. |
| P7 | After corroboration, divert the next three collector positions to the reporting site. Resume the scheduled survey afterwards. |
| P8 | Use a low-power background mode, forecast 14 days of demand and retain a 4 J reserve for loss-making duty cycles. Update the service forecast. |
| P9 | When more than 640 records are waiting at service time, add capacity for 240 satellite records in that slot, except in forced outages. |

The primary comparison uses the [same fields and power shortage as VI](../observatoryvi/ENVIRONMENT.md).
P0 and P1 must reproduce every archived high flag and the original receipt
counts. P2 onward changes the network workload. Pairing holds event timing
and indexed environmental draws constant, allowing different sensors
to transmit. It does not force the same receptions across policies.

The annual sentinel, [transport](../../src/ardora/applications/observatoryvii/Transport.h)
and fleet decisions are reduced models. They do not execute the native
MAC, BP agent or positioning stack per report. Numerical measurements
and flags are assumed to fit the original record budget. P2 combines
sampling with revised energy accounting. P8 changes idle demand and
maintenance together. P9 assumes extra capacity and does not price
satellite operations. Use the independent controls below to examine
which parts transfer to other settings.

## Reproduction from the repository root

Use the [supported toolchain](../../COMPATIBILITY.md), Python 3.14
and a C++17 compiler. Activate the built dependencies for native runs.
Use a fresh output directory for each command that creates a campaign.

~~~bash
source ./setenv
work=$(mktemp -d)
study=showcases/observatoryvii
for mode in release debug; do
    python3 tests/maritime/maritime.py observatoryvii --mode "$mode" --jobs 2 --output "$work/$mode" || exit 1
done
for file in runs.csv detectors.csv latency.csv; do
    cmp "$work"/{release,debug}/observatoryvii/"$file" || exit 1
done
python3 "$study/fusion.py" "$work/fusion.csv"
python3 "$study/run.py" "$work/study" --full --jobs 4
python3 "$study/check.py" "$work/study"
python3 "$study/energy.py" "$work/study"
python3 "$study/analyze.py" "$work/study"
python3 "$study/witnesses.py" "$work/study"
~~~

The short suite runs three days of seed 899 in ten configurations.
The full runner writes 128 cases including the 80 original-seed annual
runs, 16 new-seed runs, three smaller networks, 16 independent districts
and 13 short sensitivity cases. The energy script adds 11 matched
180-day cases. The archive retains summary rows and digests. The full
run regenerates per-case events, flags and hit times. Verify the
corresponding files against the archive before interpreting any change.
The explorer builder reads the committed archive and rewrites the
standalone HTML file with `python3 showcases/observatoryvii/explore.py`.

## Independent experiments

* [Lifecycle attribution](attribution/README.md) instruments VI and
  matches the actual deliveries to every patch. It uses a separate
  run of the VI baseline.
* [Filter and fusion tests](../../audit/ocean/vii/sensing.md) isolate
  classification and short-term sampling from network delivery.
* [Native MAC comparison](mac/README.md) runs seven profiles with two
  sources and a sink. [Channel checks](channel/README.md) cover solver
  arrivals and the separate measurement gate.
* [Fleet exercises](missions/README.md) cover vehicle loss, localization,
  rendezvous and a native waypoint example.
* [Gateway](gateway/README.md) and [convergence-layer](gateway/cla/README.md)
  controls follow the original observation bytes over native acoustic
  ingress to the shore application.

## Short and regional networks

The smaller tests activate a subset of the original field. An event in
a different sector can never be observed. Seed 1100 has no exposure in
the one-sector, one-day case. Use the extra positive control below
to verify detection on that same 16-site layout. Seed 1205 was chosen
because its event falls in sector zero. This targeted case contributes
to neither the annual comparison nor its uncertainty estimate.

~~~bash
mkdir "$work/positive"
"$work/study/campaign" 1205 9 1 1 16 exposed "$work/positive" > "$work/positive/row.csv"
for file in events.csv high.csv hits.csv row.csv; do
    cmp "$work/positive/$file" "audit/ocean/vii/exposed/$file" || exit 1
done
~~~

For 8,192 sites use the first four district runs. For 32,768 sites use
all sixteen, including those four. Each district owns its own gateway,
32 vehicles and a local coordinate system. There is no cross-district
interference, routing or resource sharing. These are aggregate workloads,
not one shared medium or a benchmark of a single simulator's memory limit.
