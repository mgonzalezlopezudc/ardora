# Bundle retention through dispatch, forwarding and reassembly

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
record. For BP5-055 the probe also samples Dispatch pending at
`bundleReceptionStarted`, before decoding can identify the subject.
At 4.2 s it offers just the first two bytes of a queued bundle. This
starts a pending reception without an identity. Refusal clears that
reception and leaves the queued bundle's bytes and holds unchanged.

The TCPCL segmentation hold remains independent of Forward pending.
A TCPCL transfer can finish submitting segments while awaiting
its final acknowledgement. The last TCP attempt releases the forwarding
hold after acknowledgement or terminal failure. The stored copy can
remain available to a later attempt. The [duplex termination cases](mandatory.md#failure-during-a-duplex-transfer)
check both states together. Expiry and terminal routing deletion clear all holds.
The existing [TCPCL residence fixture](../../../../../tests/protocol/dtn/BundleTcpResidenceExpiry.test)
checks a waiting fragment retains Forward pending throughout a distinct
fragment's transfer and expiry, without acquiring the segmentation hold.
The timing of final disposition across multiple adapters requires separate
evidence.

## Local fragment reassembly

A fragment that contributes new material but leaves a gap acquires
**Reassembly pending**, identified by source, creation time, sequence,
offset and payload length. The agent stores the reconstructed bytes and
fragment identities within the assembly. It discards the original
fragment wire images. The number of pending identities is bounded by the ADU length
because each contributes at least one previously absent byte. This metadata is not
included in the `maxReassemblyBytes` payload and private-block accounting.

When the last gap closes, the agent removes the hold from all other
fragments. If the fragment supplying byte zero was already pending, its
hold remains until delivery. If it closes the last gap itself, it never
acquires the hold. A deferred delivery retains the assembled bytes. Delivery
releases the carrier hold and payload. Expiry removes the assembly and its
holds. This follows the distinction between incomplete local delivery and
reassembly completion in [RFC 9171 §§5.7 and 5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.7).

[BundleReassembly.test](../../../../../tests/protocol/dtn/BundleReassembly.test)
runs 40 and 41 complete one identity while leaving a gap in another.
Only the original fragment that supplied byte zero exposes the complete
payload `ABCDE` before registration (BP5-092). The probe varies the
extent length, fragment offset and bundle identity independently and
checks the unfragmented identity too. It finds no complete payload
before reassembly or after delivery. In run 41 the prefix `ABZ` arrives
last. The overlapping `C` from the earlier `CDE` survives, and the
completing prefix never acquires a reassembly hold.

In run 40 the incomplete assembly expires first. One nanosecond on
either side of 1.201 s the accounted payload falls from ten bytes to
five. The completed carrier keeps its hold and bytes until delivery
at 1.5 s. Run 41 reverses the order, preserving the incomplete
assembly through delivery. Together with CRC rejection and TCPCL
expiry, these cases check release of all four modeled retention
constraints on deletion (BP5-096).
