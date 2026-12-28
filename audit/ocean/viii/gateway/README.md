# Gateway native integration evidence

The [gateway experiment](../../../../showcases/observatoryviii/gateway/README.md)
connects native underwater acoustic ingress to bundle and VDE paths. The
scenario and controls are deterministic, scoped evidence, not independent
interoperability or a full conformance test. The original observation is
version 1, source 42, sequence 0, generated at 63 s with payload
`1234567890`; its complete serialized 33 bytes are checked at generation,
buoy admission, handoff and final receipt. The original deadline is 113 s.

| Case | Expected evidence |
| --- | --- |
| ProtectedLtp | Primary-and-payload BPSec verifier accepts the whole bundle; after one lost report and one lost ACK, LTP confirms and shore receives one observation. Sender attempts: 2; receiver repeated checkpoints: 1. |
| ProtectedLtpExpired | The gap lasts past expiry; no LTP transfer or receipt. |
| ProtectedLtpWrongKey | LTP confirms its block, but the receiving BP agent refuses the protected bundle and delivers none. Transport confirmation is not application delivery. |
| ProtectedTcp | TCPCL acknowledges one transfer with 15 segments and shore receives one observation. |
| ProtectedTcpRestart | Both TCPCL owners are stopped and restarted during a delayed connection; the still-running agent retains the bundle, the sender emits 18 segments, and shore receives one observation. The scalar named `interrupted` in this implementation measures a different expiry condition, not this lifecycle event. |
| FragmentTcp / FragmentTcpExpired | Four BP fragments generate four acknowledged TCPCL transfers and one exact reconstructed observation; opening after expiry delivers none. |
| ReactiveTimeout | Failed shore bridge, missing confirmation, adapter reinjection at 69 s, satellite handoff at 70 s, one shore receipt at 96.420669 s. |
| ReactiveConfirmed / ReactiveClosed | A timely matching sink signal cancels the adapter retry; alternatively the closed satellite window leaves the retried observation to expire. |

The retry adapter observes a local sink signal and is not the native gateway's
own retry policy. TER MAC completion succeeds even when the bridge forwards to
an unbound shore port, so the retry is driven by a missing end-to-end
confirmation, not by a failed TER completion. There is no modeled return path
for the adapter signal. Same-record bytes are checked; a live SensorThings
server is not used.

The native agent explicitly rejects BPSec with source fragmentation or
reassembly. LTP rejects BP fragments and endpoint restart. Thus protection,
fragmentation and LTP recovery cannot all be claimed on one native path.
These runs do not perturb fragment ordering, inject individual LTP data
segment loss, decode BP identity and fragment extent from captured wire bytes,
or establish process/disk recovery. TCPCL restart uses a long-delay simulated
wired link; 18 aggregate sent segments do not by themselves identify segment
positions. Existing independent controls in
[BundleReassembly.test](../../../../tests/protocol/dtn/BundleReassembly.test)
exercise out-of-order fragments and gaps, and
[MarineDtnGatewayRestart.test](../../../../tests/protocol/maritime/MarineDtnGatewayRestart.test)
contrasts volatile and persistent in-simulation agent storage. Those are
separate fixture evidence, not observations in these runs.

The profiles correspond to specific behaviors described by
[RFC 9171](https://www.rfc-editor.org/rfc/rfc9171) (BPv7),
[RFC 9172](https://www.rfc-editor.org/rfc/rfc9172) and
[RFC 9173](https://www.rfc-editor.org/rfc/rfc9173) (BPSec),
[RFC 9174](https://www.rfc-editor.org/rfc/rfc9174) (TCPCLv4), and
[RFC 5326](https://www.rfc-editor.org/rfc/rfc5326) (LTP). The tests exercise
bounded implementation profiles and are not clause-by-clause conformance or
cross-implementation results.

## Run record

On 28 December 2026 the complete `run.sh` passed all ten cases, with output
under `/var/tmp/ard8-gateway-final`. Each ran as configuration repetition 0,
seed set 0, to the 123 s time limit in Cmdenv using release libraries. The
launcher used OMNeT++ 6.5.0 build `261029-ccd51e11a4`, ARDORA source head
`a9c8a80a619fb6da046f29faa12b3bef15917c71`, and INET checkout
`/home/miguel/workspace/inet-4.8.0-osg` at
`d32fbda99f64004f9797f40da6626b1b390cf033`. The loaded
`src/libARDORA.so` SHA-256 was
`5bc67e63f54f20ca2eead678d572e99b8cc531e37ec81a3fb867e526b2433a5b`;
the INET `src/libINET.so` SHA-256 was
`76cbf367743add7235d478be1ed9100823f858a4a85767fa0ca7defb03ca420b`.
The small adapter was compiled separately into the run directory. The source
head and library hashes identify what was tested; they do not prove that the
prebuilt libraries were built from those exact source revisions. Inherited
UDP-only parameters generate unused-entry warnings in the LTP and TCPCL runs.

The [observed events](events.csv) preserve the application record bytes
and times in picoseconds. The [verified scalar values](counters.csv)
include the terrestrial handoff outcome, deferred transfer, fragment
expiration and both TCP convergence-layer starts. Re-running the checker
writes both files into the selected output directory.
