# Diagnose a missing shore delivery

![Three ship confirmations occur in both runs. The listening port delivers all three records to the application. An unbound port delivers none.](../../src/chapter-art/photorealistic/one-port-apart.svg)

The ship reports three successful terrestrial VHF data exchanges (VDE-TER).
The shore application has 33 bytes. Change one digit in the destination
port and run it again. The ship still reports three successes. Shore has
zero bytes.

Follow the same three 11-byte observations for 36 s. Find the first event
that differs between the two runs.

## Where the paths separate

At the base station two events become possible. A bridge sends the
observation to shore over UDP. The radio sends a confirmation to
the ship. The ship can hear that reply even if the bridge addresses
a port where no application is listening.

![Ship sends VDE-TER data to the base station, which splits into a shore bridge UDP handoff (12.825853 s) and a separate radio acknowledgement back to the ship (13.465834 s).](../design/gateway-sequence.svg)

See [Who owns an event?](../design/architecture.md) for the module ownership
behind each lifeline.

## Run the control

Build INET and ARDORA in release mode. Load the OMNeT++, INET and ARDORA
environments in that order. Run the following Bash commands from the ARDORA
root. Each run gets a new results directory.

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

The sink listens on port 3000 in both runs. Changing the bridge's
destination to 3001 leaves the first two counts unchanged. The last
two fall to zero. At the listening port each of the three distinct
records contributes 11 bytes, giving 33 bytes at the application.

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
