# Protected acoustic-to-shore path evidence

The `AcousticSecured` configuration in
[the showcase](../../../../../showcases/observatoryvii/gateway/secured/README.md)
uses native acoustic ingress, the observation gateway, a native BPv7 agent with
`BundleSecurity` primary-and-payload integrity, a scheduled UDP convergence
layer, and the receiving bundle agent and application. The whole observation
is one bundle; fragmentation and status reports are not enabled.

A release run, repetition and seed set 0, reached its 123 s time limit. Its
record has source 42, sequence 0, generation time 63 s and the original ten
payload bytes. The recorder saw identical serialized observation bytes at
source, admission, handoff and shore receipt, at 68.000022610 s. The buoy
agent accepted and submitted one bundle; UDP submitted 228 bytes and shore UDP
received one, while the shore agent accepted and delivered one and refused zero.
The script checks those facts on each run. The sender's retained store copy later
expires; expiry is not evidence that the earlier shore delivery failed.

The application trace contains observation bytes, not a captured BPv7 wire
image. Source inspection connects the configured security modules to
`BundleEncoding::protect` at the sender and `openProtected` before admission
at the receiver. This is positive-path evidence for the implementation and
configuration, not an independent BPSec wire-format or cryptographic
conformance test, an interoperability result, or evidence of deployed key
management. The fixture key is public and the acoustic leg is outside the
bundle protection boundary.
