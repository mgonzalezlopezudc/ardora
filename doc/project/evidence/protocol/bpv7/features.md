# BPv7 and TCPCLv4 feature map

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** BP-F-* · **Stands on:** [Source profile](standards.md)

| Feature | Statements | Scope |
| --- | --- | --- |
| BP-F-WIRE | RFC9171-WIRE, RFC9171-RECEPTION | Bundle encoding, admission and disposition |
| BP-F-IPN | RFC9758-IPN | Endpoint comparison |
| BP-F-FORWARD | RFC9171-FORWARD, RFC9171-EXTENSIONS, RFC9171-DISPATCH | Creation time, lifetime, forwarding extensions, dispatch and retention |
| BP-F-FRAGMENTS | RFC9171-FRAGMENTATION, RFC9171-REASSEMBLY, RFC9171-DISPATCH, RFC9171-RECEPTION | Plain fragmentation and reassembly with CRC-validated opaque private blocks |
| BP-F-REPORT | RFC9171-REPORT, RFC9171-RECEPTION | Status reports and bundle deletion reasons |
| BP-F-REGISTRY | RFC9713-REGISTRY | Administrative receiver |
| BP-F-TCP | RFC9171-CLA, RFC9174-SESSION, RFC9174-CONTROL, RFC9174-TRANSFER | TCPCLv4 contact, session control and segmented bundle transfer |
| BP-F-BPSEC | RFC9171-BPSEC, RFC9172-BLOCKS, RFC9173-CONTEXT | Reference vectors and bounded receiver checks |
| BP-F-CLA | RFC9171-CLA | TCP convergence and UDP pacing |
