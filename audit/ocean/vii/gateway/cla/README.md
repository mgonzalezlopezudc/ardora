# Acoustic-to-LTP integration

The [new scenario](../../../../../showcases/observatoryvii/gateway/cla/README.md)
runs the native acoustic radio, observation gateway, BP agent, LTP sender and
receiver, and final observation sink in one simulation. Exact observation bytes
are checked from source to shore; LTP attempts, confirmation and BP delivery
are checked separately. The baseline, delayed-contact and expired-contact
controls passed with the prebuilt release on 28 December 2026. A local BP
admission and an LTP confirmation are distinct from final application receipt.

| Configuration | LTP opening | Attempts / confirmed | Shore observation |
|---|---:|---:|---|
| AcousticLtp | 68 s | 1 / 1 | source 42, sequence 0, unchanged bytes |
| AcousticLtpGap | 80 s | 1 / 1 | same |
| AcousticLtpExpired | 115 s | 0 / 0 | none; gateway BP agent expires the bundle |

The sensor and buoy radio are underwater, 10 m apart. The onward convergence
layer uses a wired UDP/IP link; the gap is configured in the LTP endpoints.
The 16-byte LTP segments do not demonstrate BP fragmentation. The recorder
checks the observation data unit but not the BP primary fields or each LTP
segment. BPSec, persistence across crash and application delivery status are not combined into the LTP chain. The separately tested evidence and
standards profile remain in the [parent matrix](../README.md).

## TCPCLv4

The native active and passive [BundleTcpCla](../../../../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.ned)
endpoints replace LTP on the same wired link. The separately defined
`TcpObservation` network omits the UDP/LTP-specific `bundleOut` gate, because
TCPCL delivers into the agent through its configured module interface. The
actual acoustic observation reaches the registered sink with unchanged bytes
when the session starts at 68 s or 80 s. Starting at 115 s occurs after its
113 s deadline: no bundle is acknowledged or delivered. The two successful
runs each use six TCPCL transfer segments; these are not BP fragments. Checks
include the sender acknowledgement, receiver transfer and shore BP delivery.
All three ran and passed in release mode on 28 December 2026. TLS, BPSec,
connection interruption, external peer interoperability and BP primary-block
identity are outside this run.
