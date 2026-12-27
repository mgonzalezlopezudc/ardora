# Underwater observations through the buoy

This scenario follows four observations from a submerged source over the native
acoustic radio into one buoy queue. Four disjoint service windows select direct
UDP, terrestrial VDE, satellite VDE and BPv7, respectively. The last record is
stored until a UDP convergence-layer contact opens at 82 s. A control moves that
contact to 123 s, after the record's 122 s deadline. Both cases check the actual
serialized observations at source, buoy admission, handoff and shore receipt.

```text
sensor --acoustic--> buoy queue --UDP---------------------> shore
                                --terrestrial VDE--> bridge -> shore
                                --satellite VDE----> bridge -> shore
                                --BPv7 store --UDP contact--> BP sink
```

Run from the ARDORA root with an already built release library and its INET and
OMNeT++ environment:

```sh
source ./setenv
showcases/observatoryvii/gateway/run.sh /tmp/observatory-vii-gateway
```

The script runs all four configurations and checks the CSVs, selection masks and
wire bytes. Output files and logs remain in the supplied directory (or a new
temporary directory if omitted). The source is at simulation z = -5 m and the
receiver is at z = -5 m, 10 m away; the latter represents the submerged radio
on the buoy, not a modeled above-water-to-underwater radio transition. The
windows are deliberate controls, not measured contact predictions. Each original record
uses one service; this sequence demonstrates alternate available paths, not
retry of the same record after a failure. The separate fallback tests described
in the [evidence matrix](../../../audit/ocean/vii/gateway/README.md) exercise
failures and deadlines.

`map_receipts.py` translates actual sink records to **candidate** SensorThings
1.1 observation payloads. Supply the Unix UTC epoch at simulation zero and an
existing datastream ID, for example:

```sh
python3 showcases/observatoryvii/gateway/map_receipts.py \
  /tmp/observatory-vii-gateway/AcousticSequence-dtn.csv \
  --epoch-seconds 946684800 --datastream-id example
```

The payload is an opaque base64 string, not an inferred temperature. Source ID,
sequence and original simulation nanoseconds remain in `parameters`; a sequence
is a decimal string to preserve all 64 bits. The timestamp is meaningful only
for the supplied epoch. The datastream must define the result encoding, property,
unit, sensor and feature of interest. This script neither creates those entities
nor talks to a server, and its output is not proof of SensorThings compliance.
Records received by different sinks are not deduplicated across calls.

The BP contact uses UDP rather than LTP or TCPCL; BPSec, BP fragmentation and
restart are not enabled in this scenario. The evidence matrix distinguishes
separate native tests from this integrated run and lists untested requirements.

## Replicated observation on satellite

The two additional cases use simultaneous optical and acoustic copies.
Both reach the same buoy. The terrestrial VDE bridge forwards to an
unbound port. In `SatelliteRescue` the gateway hands the second copy
to satellite while the first is unconfirmed. In `SatelliteClosed`
both copies take the failed terrestrial route. Compare the handoffs,
wire bytes and final sink counts to distinguish proactive diversity
from retry after a confirmed failure. The missed BP contact case runs
to 126 seconds so the entire 123–124 second contact elapses.

For the same acoustic ingress over LTP and TCPCLv4, run the
[convergence-layer controls](cla/README.md). Their sender records
expire even after successful transfers. Check the recipient trace
and actual transfer counters when deciding if a delivery succeeded.

[Fragmentation and delivery reports](bp/README.md) and
[whole-bundle integrity protection](secured/README.md) are separate
experiments with independent sender and receiver checks.
