# Integrity-protected observation to shore

One observation travels over the native underwater acoustic link to the buoy,
then in a whole BPv7 bundle over a scheduled UDP convergence-layer contact to
shore. The buoy and shore agents use `BundleSecurity` in
`primaryAndPayloadIntegrity` mode: the BPSec integrity block covers the
primary block and the payload. This is integrity protection, not encryption.
The static key is a public simulation fixture and is unsuitable for deployment.

```sh
source ./setenv
showcases/observatoryvii/gateway/secured/run.sh /tmp/observatory-vii-secured-run
```

Use a fresh output directory. The script runs release configuration
`AcousticSecured`, repetition 0, and checks the original serialized observation
at source, buoy admission, BP handoff and receiving application. It also checks
the agent and UDP convergence-layer counts and submitted byte count. The
record is generated at 63 s, offered at 64 s and received just after the
68 s contact opens. The acoustic receiver represents the buoy's submerged
radio; the contact schedule is a scenario choice, not a measured prediction.

The shore agent invokes its configured protected-bundle decoder before admitting
and delivering this record. The CSV's `wire_hex` is the observation delivered
to the application, not a capture of the BPSec block on the link. The byte count
and successful configured verifier support the integrated path; this run does
not independently decode a packet capture, test rejected inputs, prove
interoperability, or model key management. See the [run evidence](../../../../audit/ocean/vii/gateway/secured/README.md).
