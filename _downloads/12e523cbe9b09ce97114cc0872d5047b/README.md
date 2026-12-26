# Observation forwarding over VDE-TER

The ship has a sensor reading ready for shore. Before sending the data it
must obtain radio resources. Trace the request, the allocation and the data
separately so you can account for the wait at the surface.

The `VdeTer` configuration runs the stationary composition from the [example](../../examples/maritimegatewayvde/README.md).

The [coastal observatory comparison](../maritimegateway/SurfaceObservatory.md) uses a common workload and service window across wired UDP and VDE-TER runs.

The underwater sensor sends a UDP observation by sound. The ship requests
radio service and sends the reading in Message 92 on a random access resource
(RAC). The base station replies with Message 13 on ASC. Follow that reply back
to the ship. Separately, follow the reading from the base station over UDP to
the shore sink. Only the sink can confirm application receipt.

| Module | Scalar | Meaning |
|---|---|---|
| `ship.terApp` | `submitted` | Requests handed to the TER socket |
| `ship.terApp` | `completedSuccess`, `completedFailure` | Terminal socket results |
| `ship.terApp` | `outstanding` | Submitted requests awaiting a terminal result |
| `baseStation.terApp` | `handedOff` | Valid received records handed to the shore UDP bridge |
| `shore.app[0]` | `unique` | Distinct observations received at the final sink |

The 24 s showcase yielded one submission, one successful completion, zero
failures, zero outstanding requests and one unique record in each of five
debug runs using seed sets 0 through 4. The [gateway protocol test](../../tests/protocol/maritime/vde-ter-gateway.md)
also exercises loss between the base station and the sink and loss of the
reverse acknowledgment. The observation data and node positions are synthetic.

Open [VdeTer.anf](VdeTer.anf) after running the configuration to chart the
six counters. The chart averages each counter over the available runs.

## Bulk observatory

The [bulk configurations](bulk-observatory.ini) send a 320 B object in two
segments over the same acoustic UDP and acknowledged TER path. Each
segment carries the object's original generation time. The shore app
reassembles the object and checks its CRC and age.

```sh
ardora --debug -u Cmdenv -f bulk-observatory.ini -c BulkTer
```

Use the other configuration names to run the shore expiry and unbound
port controls. The following counts matched in seed-zero debug and
release runs.

| Configuration | TER completions | Base-station handoffs | Complete objects | Expired objects |
|---|---:|---:|---:|---:|
| `BulkTer` | 2 | 2 | 1 | 0 |
| `BulkTerShoreExpiry` | 2 | 2 | 0 | 1 |
| `BulkTerUnboundShorePort` | 2 | 2 | 0 | 0 |
