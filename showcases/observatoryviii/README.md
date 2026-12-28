# Observatory VIII · What can still reach shore?

On day 5 at 06:20, sector 28 loses its normal vehicle contact. A second
acoustic receiver hears high readings from the seabed. A regular shore
outage is already in progress. Does the operator learn of the change in
time to act?

[Open the offline explorer](doc/explorer.html) to switch individual
failures, replay the event and compare the decision rules. The
[study report](../../audit/ocean/viii/README.md) contains the outcomes,
including the failed controls. The [plan](../../plan/pending/maritime-u101-u120.md)
defines the comparisons and targets. The
[evidence map](../../audit/ocean/viii/coverage.md) links each question
to the checks and the limits of the result.

[![Two paths at minute six in Fusion Qtenv](doc/replay/confirmation.png)](doc/replay/replay.mp4)

[Watch the silent film](doc/replay/replay.mp4) or
[run the Fusion replay](doc/replay/README.md). Counts are cumulative
high readings at the named endpoint in the first sampling frame.

## Follow one observation

~~~mermaid
flowchart LR
   S[Site 1817] -->|sample by +2 min| C[Local receiver at +3]
   C -->|same site and acquisition| G[Gateway at +4]
   G -->|regular link closed| Q[Bounded queue]
   Q -->|distress capacity| H[Shore at +6]
   C --> A[Local decision]
   G --> B[Gateway decision]
   H --> D[Shore decision]
   D --> V[Event scorer]
   F[Hidden field calendar] --> V
~~~

The sector has 64 sites in an 8 × 8 grid. The patch covers 16 sites at
onset. The supplementary receiver has 12 acoustic opportunities. The
first four high reports reach shore at minute five. They are in a line.
The rule tests the **arriving** instrument against earlier peers. Each
arrival has only one earlier neighbor. At minute six, instrument 1817
joins 1809 and 1810, satisfying the three-site rule. When the same
gateway has no satellite path, no high record from this frame reaches
shore. The local warning is still valid at the collector.

### What changes from VII?

The [reference runner](reference.py) builds the original VII P9 source
for each annual control. Only the storm diagnosis applies four switches
to a temporary pinned copy. The all-on and all-off results must equal
VII's archived rows. The [VIII runner](campaign.cc) retains the original
environment, harvest shortage, battery model, vehicles and indexed
instrument errors. No weather or patch truth is passed to the alarm
selector. Common events do not imply identical deliveries.

* The original P9 samples at minute five and scores at the end of the
  20-minute frame. It updates a trend at shore and can lower the anomaly
  threshold on corroborated reports. VIII instead forwards sensor flags
  based on a local residual of at least 1 °C. These flags can differ
  even for the same instrument. Faster sampling adds 0.1 mJ per full
  measurement to the previous 2 mJ. The proxy still costs 0.04 mJ.
  These processing costs and timing assumptions are synthetic.
* The supplementary receiver is fixed at the sector center at 5 m depth.
  It can retry high observations after a failed transfer or a missed
  collector. A successful primary attempt in rough conditions can also
  produce one redundant copy. Both operations draw from 12 attempts
  per frame, costing the sensor 1.5 mJ each. Relay power, infrastructure
  and a separate return channel are outside the sensor budget. A pending
  observation can be retried in the following frame before local expiry.
* Each local high reading gets a gateway copy one minute later. Their
  two selectors have independent state, with a reliable handoff assumed.
  The shore selector sees only delivered readings. Endpoint decisions
  run in receipt order in [the replay](decisions.py). They cannot change
  past transmissions. Within the collection simulation, adjacent flags
  from the same acquisition frame do affect priority and investigation.
* The 40-minute witness bound is inclusive from frame start. Two
  adjacent peers of the trigger suffice even if they are not adjacent
  to each other. Select in site order and never wrap a row. The adaptive
  exception accepts two distinct sites if both flagged the same current
  and preceding frames, with all four records still fresh. A sector
  cannot generate a second alarm for 120 minutes.
* Only the scorer consults patch membership. Credit the first alarm
  with a selected witness in the patch at acquisition, in its sector
  and within 240 minutes of onset. Other alarms, including repeats,
  count as unmatched. P95 uses credited events only. An event with
  no credited warning remains in the recall denominator.

This is a comparison between two packages of assumptions. To isolate
the effect of corroboration, use the three rules scored on identical
VIII evidence. To isolate backup resources, compare the four disrupted
VIII cases. These controls answer different questions.

## What happens at the gateway?

The [minute scheduler](../../src/ardora/applications/observatoryviii/Service.h)
has 8,192 places. Each identity consists of deployment, site and
acquisition frame. Originating instruments hold one reading at a time,
so a copy arriving after admission cannot create a new opportunity.

| Class | Selection | Latest delivery from frame start |
|---|---|---:|
| Emergency | First current corroborated reading per sector | 5 min |
| Confirmation | Other current corroborated readings | 15 min |
| Anomaly | Remaining high readings including delayed retries | 30 min |
| Routine | Ordinary readings outside the history subset | 360 min |
| History | Ordinary readings with (site + frame) divisible by 13 | 1,440 min |

Charge urgency from frame start, even for a retry. The scheduler serves
the earliest deadline first. Every sixteenth ordinary departure reserves
service for the oldest waiting routine or history record when available.
An incoming higher class can displace an entry in the lowest available
class when the queue is full. Pending, expired and dropped work remain
in the ledger. Movement follows VII's inspection schedule, which allows
five minutes of transit between collection positions.

The first delivery is at +5 and the last at +20, excluding the experiment
horizon. Sixteen minute opportunities divide the previous 320 terrestrial
and 240 satellite records per frame into 20 and 15 per minute. A backlog
over 640 can buy another 240 places outside disruption. During a storm
all three sources close. The supplemental path reacts to unavailability
of terrestrial service and can carry four urgent records per service
minute after ordinary satellite places have been used. This presumes
outage information available at service time. For a timeout-driven
retry after actual handoff see the separate native gateway experiment.

## Reproduce the comparisons

Use the [supported toolchain](../../COMPATIBILITY.md), a C++17 compiler
and Python 3.14. Start at the repository root with a built ARDORA and
matching INET for native or maritime-suite runs. For restricted CPU
capacity reduce the job count. The two annual panels require fresh
output directories and can run for much longer than the short checks.

~~~bash
source ./setenv
work=$(mktemp -d)
study=showcases/observatoryviii
archive=audit/ocean/viii
for mode in release debug; do
    python3 tests/maritime/maritime.py observatoryviii --mode "$mode" --jobs 2 --output "$work/$mode" || exit 1
done
for file in runs scores events traffic; do
    cmp "$work"/{release,debug}/observatoryviii/"$file.csv" || exit 1
done
python3 "$study/test_verify_warnings.py"
python3 "$study/reference.py" "$work/storm" --jobs 2
python3 "$study/run.py" "$work/dev" --study development --jobs 2
python3 "$study/extract.py" "$work/dev" "$work/replay.csv"
cmp "$work/replay.csv" "$archive/replay.csv"
python3 "$study/reference.py" "$work/control" --annual --jobs 4
python3 "$study/run.py" "$work/new" --study annual --jobs 4
python3 "$study/compare.py" "$work/control" "$work/new" "$work/analysis"
cmp "$work/analysis/summary.json" "$archive/annual/summary.json"
python3 "$study/inspect_miss.py" "$work/control" "$work/new" "$work/analysis"
cmp "$work/analysis/cooldown.csv" "$archive/annual/cooldown.csv"
~~~

The annual comparison checks every paired calendar and event time,
all adaptive warnings, observation identities, energy and custody totals.
The [independent scorer](verify_warnings.py) reconstructs the normal
field directly from ordered receipts. The calibrated measurement
question remains separate. Regenerate the offline HTML from the
committed development archive with `python3 "$study/explore.py"`.

## Companion experiments

* [Packet-level access](mac/README.md) measures competing sensors
  on the native acoustic medium.
* [Gateway recovery](gateway/README.md) carries the acoustic observation
  through bundle or VDE delivery. Inspect the timeout and timely receipt
  controls together.
* [Vehicle operations](operations/README.md) includes localization
  uncertainty, a vehicle loss, finite charging and service tariffs.
* [Regional workload](region/README.md) puts 16 districts in competition
  for radio and gateway opportunities. It uses its own shorter horizon.

The annual collector credits and queues are reduced models. They do
not execute native packets, fleet logistics or the regional model per
observation. Numerical agreement across these studies is not assumed.
