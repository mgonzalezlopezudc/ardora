# Bundle dispatch and forwarding retention

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 profile](../../protocol/bpv7/standards.md), [observation ledger](../../../audit/campaign/observations.csv)

An originated bundle acquires **Dispatch pending** when the bundle
protocol agent (BPA) creates its stored entry. A received wire image
carries the same hold during reception and, if admitted to the store,
hands it over to the stored entry. The bundle identity becomes
observable when the envelope can be decoded. Starting nonlocal
forwarding adds **Forward pending** before clearing **Dispatch pending**.
The forwarding queue takes ownership at that transition, even if a link
will only open later. These transitions follow [RFC 9171 §§5.2, 5.4 and 5.6](https://www.rfc-editor.org/rfc/rfc9171.html#section-5).

[BundleLifecycle.test](../../../../../tests/protocol/dtn/BundleLifecycle.test)
submits three application requests at 1 s using a configured IPN source
with a single member. It checks the pending state at each stored
identity, including both extents of the fragmented request in run 1.
The local request delivers one byte at its registered service. The
nonlocal bundles enter the forwarding queue immediately and wait until
the 3 s UDP contact. The fixture checks the same identities before the
contact and at submission, including the wire identity and exact payload
of each fragment. Run 2 removes the contact. No bundle is submitted, and
its forwarding hold remains.

The relay checks that each intact whole bundle or fragment has Dispatch
pending when reception identifies it, before the relay creates a queued
record. A separate direct BPA admission compares two incoming local
bundles with valid primary blocks. The one with a corrupted payload CRC
is rejected and the intact control delivers. Neither leaves a pending
record. Reception observation starts when the envelope supplies the
identity, so it only partially covers BP5-055.

The TCPCL segmentation hold remains independent of Forward pending.
A TCPCL transfer can finish submitting segments while awaiting
its final acknowledgement. The last TCP attempt releases the forwarding
hold after acknowledgement or terminal failure. The stored copy can
remain available to a later attempt. The [duplex termination cases](mandatory.md#failure-during-a-duplex-transfer)
check both states together. Expiry and terminal routing deletion clear all holds.
The existing [TCPCL residence fixture](../../../../../tests/protocol/dtn/BundleTcpResidenceExpiry.test)
checks a waiting fragment retains Forward pending throughout a distinct
fragment's transfer and expiry, without acquiring the segmentation hold.
This review covers entry into forwarding. The timing of final disposition
across multiple adapters and the separate named reassembly hold require
their own evidence.
