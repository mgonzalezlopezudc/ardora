# Acoustic observations through resilient bundle contacts

Run the ten deterministic release-mode cases from the repository root:

```sh
source ./setenv
showcases/observatoryviii/gateway/run.sh /var/tmp/ard8-gateway-results
```

The output directory must be empty. The script compiles an experiment-local
retry adapter there, runs one simulation at a time, and checks the recorded
observation bytes, run identities, delivery and counters. The 33-byte record
starts at a submerged acoustic source at 63 s and is admitted by the buoy.
The radio on the buoy is submerged; this is not an air-to-water link.

* `ProtectedLtp` protects a whole BPv7 bundle with primary-and-payload
  integrity and sends it through LTP. The first report and first report ACK
  are intentionally suppressed. `ProtectedLtpExpired` keeps the contact
  closed beyond the original deadline. `ProtectedLtpWrongKey` makes the
  receiver reject the bundle despite LTP confirmation.
* `ProtectedTcp` carries the same protected observation over TCPCLv4.
  `ProtectedTcpRestart` shuts down both convergence layers during the
  exchange and restarts them, retaining the bundle in the still-running
  agent. Its wired link has an intentionally long delay. The receiver gets
  one original observation; the sender emits 18 segments versus 15 in the
  normal run. These counters do not independently identify every segment
  or demonstrate disk persistence.
* `FragmentTcp` fragments the observation into four BP bundles, sends each
  in a TCPCL transfer, and reassembles the original bytes at shore.
  `FragmentTcpExpired` opens the session after expiry. This case does not
  inject out-of-order fragments or establish fragment extent from a capture.
* `ReactiveTimeout` sends the original over terrestrial VDE, whose bridge
  uses an unbound destination. The local adapter holds one copy of the
  actual terrestrial handoff and, after five seconds without a matching
  sink signal, reinjects it into the native gateway; satellite service
  then delivers it. `ReactiveConfirmed` cancels the retry when the matching
  terrestrial receipt arrives in time. `ReactiveClosed` closes the satellite
  opportunity and the original expires in the gateway queue.

The adapter is an experimental reliability layer, not a feature of the
native gateway. Its sink signal is an ideal local observation of delivery,
not an over-the-air acknowledgement. Timeout means missing confirmation;
the TER service itself reports success in this example. The adapter retains
one record, retries at most once, and the gateway preserves the record's
original creation time and deadline. It is not a general retry protocol.

The native security profile rejects BP fragmentation and reassembly; native
LTP accepts whole bundles only and does not support restarting its endpoint.
Accordingly these are complementary supported paths, not one run containing
all mechanisms. LTP segmenting is different from BP fragmentation. The static
key is a public test fixture, and no TLS, key management, external peer,
production contact prediction, or full standards conformance is claimed.
See the [evidence record](../../../audit/ocean/viii/gateway/README.md).
