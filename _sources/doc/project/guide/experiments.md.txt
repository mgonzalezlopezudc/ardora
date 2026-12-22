# Diagnose a missing shore delivery

Does a successful terrestrial transfer mean the observation reached shore?
Compare two runs that differ only in the destination port of the final UDP
leg. Both send three 11-byte observations and stop at 36 s.

## Run the control

From the ARDORA root with both release libraries built and the three
environments loaded, run this Bash block. Each invocation creates a fresh
results directory.

```bash
(
    set -eu
    cd showcases/maritimegatewayvde
    results=$(mktemp -d)
    echo "$results"
    for config in ObservatoryVdeTer ObservatoryTerUnboundShorePort; do
        ardora --release -u Cmdenv -f surface-observatory.ini \
            -c "$config" -r 0 --result-dir="$results" > "$results/$config.log"
    done
    grep -E ' (handedOff|completedSuccess|unique|uniquePayloadBytes) ' "$results"/*.sca
)
```

Read `handedOff` at `baseStation.terApp`, `completedSuccess` at
`ship.terApp`, and `unique` and
`uniquePayloadBytes` at `shore.app[0]`.

| Destination | Bridge handoffs | Ship confirmations | Unique receipts | Application bytes |
|---|---:|---:|---:|---:|
| Port 3000, listening | 3 | 3 | 3 | 33 |
| Port 3001, unbound | 3 | 3 | 0 | 0 |

The shore bridge sends to port 3001 in the control while the sink listens
on 3000. Both runs reach the bridge three times, yet only the listening port
delivers the records. The sequence below shows why the ship's radio
acknowledgement succeeds even when the final UDP leg fails:

![Ship sends VDE-TER data to the base station, which splits into a shore bridge UDP handoff (12.825853 s) and a separate radio acknowledgement back to the ship (13.465834 s).](../design/gateway-sequence.svg)

See [Who owns an event?](../design/architecture.md) for the module ownership
behind each lifeline.

## Trace the first difference

To reproduce the event order, add `--record-eventlog=true` and
`--eventlog-file="$results/$config.elog"` to the simulation command above.
Follow one source and sequence through admission, queue release and base
station reception. From there, trace two paths independently.

- For delivery, follow the bridge’s UDP datagram to the destination port
  and check the first receipt at the shore application.
- For confirmation, follow the base station’s acknowledgement to the
  ship and match the completion to the outstanding request.

Compare the first differing event on each path. Check pending work at the
stop time before calling a record lost.

## Extend the comparison

Choose the quantity to estimate before looking at outcomes. For delivery
by 36 s divide unique receipts by records generated in the same workload.
For freshness, subtract generation time from first receipt time. The
unbound run has no observed delivery ages. Reporting a mean of zero would
make a failed service appear instantaneous.

For stochastic studies, keep geometry, offered traffic and measurement
windows matched within each pair. Verify that random streams still drive
the intended inputs after a code change. Compute each run’s metric first,
then the paired difference for each independent seed. Report the number
of pairs, uncertainty interval, exclusions and stopping rule. The two
runs above demonstrate a mechanism and supply no estimate of variation
across seeds.

Retain the command, build identities, input digests, raw results and
reduction script. See `tests/maritime/research.md` for the paired study
tools and `tests/maritime/README.md` for the runner’s output files.
