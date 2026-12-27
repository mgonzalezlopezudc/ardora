# Acoustic observation over LTP and TCPCLv4

These configurations replace the bundle UDP convergence layer in the
[acoustic gateway scenario](../README.md) with two native `BundleLtpCla`
endpoints. The underwater source emits one record at 63 s; the buoy admits it
and submits it to BP at 64 s. The LTP sender offers its stored bundles at 68 s
and uses 16-byte segments over UDP on the existing wired buoy-to-shore link.
The ordinary registered BP observation sink receives the reconstructed record.

```sh
source ./setenv
showcases/observatoryvii/gateway/cla/run.sh /tmp/observatory-vii-ltp
```

The script checks the exact v1 record bytes and source/sequence at generation,
acoustic admission, BP handoff and final shore receipt. It also checks LTP
attempt and confirmation counters and BP delivery. In the baseline, shore
receives at 68.00004405 s. A scheduled gap from 67 to 80 s defers the transfer
until 80.00004405 s. A gap through 115 s exceeds the original 113 s observation
deadline: the stored bundle expires, no LTP transfer begins and no observation
arrives. The LTP gap is modeled by the endpoints; no physical link failure is
injected. These are deterministic research inputs, not measured contacts.

The inherited unified configuration contains UDP-CLA-only parameters that are
unused after the CLA is replaced; OMNeT++ reports these as unused configuration
entries. The scenario checks observation identity and native LTP counters, not
BP primary-block identity or individual LTP segment bytes. The LTP configurations do not enable
BPSec, BP fragmentation or a satellite retry. LTP segmenting is distinct
from BP fragmentation. The related evidence and limitations are recorded in
the [audit](../../../../audit/ocean/vii/gateway/cla/README.md).

## TCPCLv4 variant

The same command also runs `AcousticTcp`, `AcousticTcpDelayed` and
`AcousticTcpExpired`. Their separate `TcpObservation` network replaces the
UDP CLA with native active and passive [TCPCLv4 owners](../../../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.ned).
The first two start the TCP session at 68 and 80 s and deliver the exact same
observation. With a 16-byte maximum incoming segment, the active endpoint sends
six TCPCL transfer segments and receives one transfer acknowledgement. Starting
the session at 115 s, after the 113 s observation deadline, produces no
transfer or shore delivery. The delayed start is a scheduled session opening,
not an interrupted connection. It uses no TLS or BPSec.
