# Observatory XIV · When should the buoy wait?

Waiting for the coastal station helps when it comes back quickly. If it
stays down, the same choice can leave shore without a warning. In this
experiment a buoy can wait for a limited time, then send through a
satellite or a collection vessel. To decide, it sees the current queue,
its remaining allowance for transmission attempts and its own history
of coastal service. The [measured comparison](../../audit/ocean/xiv/README.md)
shows when a newer reading reaches shore first.

## Try one decision

Build [ARDORA and INET](../../COMPATIBILITY.md) in release mode. From the
repository root, run the recovery case with a fixed waiting limit.

~~~bash
source ./setenv
work=$(mktemp -d)
cd showcases/observatoryxiv
ardora --release -u Cmdenv -c WaitCoastRestore -r 0 \
    '--*.gateway.app[0].waitPolicy="bounded"' --result-dir="$work"
head -n 15 "$work/choices.csv"
~~~

The first reading enters the queue at 63.564 s. At 64 s, the buoy could
choose satellite or vessel service. Instead, it checks again every
second. At 74 s, it observes the coastal path and immediately hands off
the reading. Run `WaitNoCoast` in another directory and compare the rows
before 74 s. The buoy makes the same decisions, then it sends by
satellite when the first reading has spent 11 s in the queue.

The [network from XIII](../observatoryxiii/README.md) carries the same
two scans from three underwater sensors through a moving autonomous
underwater vehicle to the surface buoy. The buoy can hand off to
terrestrial or satellite VHF data exchange (VDE), or submit a Bundle
Protocol version 7 observation for delay-tolerant networking (DTN).
Only shore receipts count toward [XI's warning](../observatoryxi/model.py).
The simulation makes all dispatch decisions. The detector runs afterward.

## How the buoy decides

The [opt-in gateway](WaitingGateway.ned) keeps XIII's first-in, first-out
queue, native radio requests and bundle admissions. An outstanding request
can make a path busy inside its service window. If every path is closed
or busy, the scheduler wakes the queue at an opening, completion or
expiry. The [decision rule](../../src/ardora/applications/maritimedtnvde/MarineWaitingPolicy.h)
receives only current readiness. Future openings, collector contacts and
shore receipts are absent from its inputs.

Every policy rejects unaffordable attempts and estimated arrivals at or
after the report's 40 s lifetime. All delivery priors equal one. The
inherited delay and attempt energy estimates are 5 s and 3 J for coastal
VDE, 12 s and 0.5 J for satellite VDE, and 18 s and 0.1 J for DTN.
These priors rank services. Actual arrivals and radio energy come from
the simulation.

| Policy | When at least one path qualifies |
| --- | --- |
| `existing` | Select the shortest estimated delay, as in XIII. |
| `coast` | Disable both alternatives and use coastal VDE when ready. |
| `bounded` | Prefer coastal VDE. Defer a fallback until the head report has waited 11 s since admission. |
| `adaptive` | Use the 11 s limit if a previous decision saw coastal service ready within 12 s, otherwise use 3 s. Below 6 J remaining, immediately select the least costly qualifying service. |

Both waiting rules reconsider a voluntary wait after at most 1 s and
stop waiting early if another review would push the fastest qualifying
estimate to the deadline. The limit bounds voluntary delay while a
fallback qualifies. A report can still expire if every path is unusable.
None of the policies skips an older head report.

The full allowance of 18 J covers six coastal attempts. Each handoff
debits its estimated cost once, even if delivery later fails. This
separate budget represents energy allocated to dispatch. The power
meters continue to run even when the allowance reaches zero.

## Read one report across the tables

Join `packets.csv` and `choices.csv` on scenario, policy, source and scan.
Scan 0 is the first report from that source. Times ending in `_ps` are
absolute simulation picoseconds except for `queue_age_ps`, which measures
time since admission. An empty event time means that event never occurred.

* A choice records the queue depth, report deadline, pre-debit allowance
  in millijoules and most recent earlier decision with a ready coast.
  The readiness mask adds 2 for terrestrial, 4 for satellite and 8 for
  bundle admission. A value of 12 therefore offers both alternatives.
  An empty review time leaves waking the queue to the scheduler.
* A handoff identifies the chosen service. For DTN, completion records
  local admission. For VDE, it records the service result. A zero result
  indicates success at that boundary. Only `receipt_ps` proves that shore
  accepted the observation. The [observation guide](../../doc/src/users-guide/ch-observations.rst)
  explains why an observation keeps its identity across these handoffs.
* Each `summary.csv` row covers six offers. The warning time and receipt
  age fields are in seconds. Use `pairs.csv` to see which independent and
  common-cause schedules contribute to each row in `resilience.csv`.

## Reproduce the 60 runs

Use Python 3.11 or later and libraries built for each selected mode.
From the repository root, keep the fresh output directories for replay.

~~~bash
source ./setenv
work=$(mktemp -d)
study=showcases/observatoryxiv
archive=audit/ocean/xiv
python3 -m unittest discover -s "$study"
for mode in release debug; do
    python3 "$study/run.py" "$work/$mode" --mode "$mode"
    for table in packets choices summary pairs resilience; do
        cmp "$archive/$table.csv" "$work/$mode/$table.csv"
    done
done
python3 "$study/run.py" "$work/release" --replay
~~~

The [campaign](campaign.py) crosses four policies with 15 configurations.
Each uses run 0, seed 0 and a 123 s horizon. The coast-only overrides
are applied by the campaign when it selects that policy. The wrapper
records commands, effective configurations, binary identities and input
hashes. The [native checks](native.py) reconcile both sinks with packet
identities, completions, bundle counts and energy meters. The [independent
reconstruction](study.py) checks every choice and its timing, then compares
histories across different futures. The [runner](run.py) also checks
all matching XIII packet and metric fields against the archived controls.

To inspect the retained evidence without a simulator, run the unit tests
or list the captures with `tar -tzf audit/ocean/xiv/raw.tar.gz`. Regenerate
the figure with Matplotlib using
`python3 audit/ocean/xiv/plot.py audit/ocean/xiv "$work/waiting.png"`.
