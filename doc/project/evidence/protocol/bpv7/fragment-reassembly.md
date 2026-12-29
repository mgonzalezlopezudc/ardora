# Bounded BPv7 fragmentation and reassembly

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9](../../../../../plan/pending/u9-delay-tolerant-networking.md)

The tail of a bundle arrives first. Before the missing prefix gets there,
another fragment overlaps the tail. Which bytes should the receiver keep?

`BundleProtocolAgent.maxReassemblyBytes` enables local reassembly for
plain bundles with a nonzero creation timestamp and CRC-32C on the
primary and payload blocks. The agent groups accepted fragments by
source node and creation timestamp, including the timestamp sequence.
Each group must agree on destination, total application data unit (ADU)
length, and expiry. Before any storage is allocated, the decoder
validates the fragment extent, the canonical block numbers, and each
checksum in the supported profile. [RFC 9171 §§4.2.2, 4.3.1 and 5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.2).

A suffix carrying `CDE` at offset 2 supplies those bytes immediately.
When `ABZ` at offset 0 arrives, it fills the first two positions and the
ADU becomes `ABCDE`. This combines the material extents, the ranges
whose bytes have already arrived, in first-arrival order. Each later
fragment must agree on the ordered bytes of the replicated private
blocks. Once offset zero arrives, it also establishes the full ordered
private-block list, which can include blocks absent from all suffixes.
An incompatible fragment leaves the existing material intact. Delivery
requires every ADU byte and an active local service, and a compatible
complete bundle can supply missing material. [RFC 9171 §5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.9).

Reassembly reserves the full ADU length and accounts for one serialized
copy of each retained private block. For the example in the native
fixture, a five-byte ADU and a 14-byte replicated block use 19 bytes.
Offset zero adds a 13-byte block, reaching the 32-byte budget. At a
31-byte limit, offset zero is refused before it changes the retained
material. `reassemblyBytes` and `peakReassemblyBytes` expose the current
and high-water totals. The allocation also has a coverage bitmap, with
separate limits on combined active and completed entries and on retained
expiry-report subjects. Delivery releases the material while retaining
the identity until the exclusive expiry tick. Expiry releases incomplete
material, and a lifecycle stop or crash discards volatile state.

## Origination and relay

The [B19 assessment](../../../../../audit/phase-g/README.md) recorded that
the old receiver refused fragments with a replicated or first-fragment-only
private block. Running the new suffix-first case 30 with both unchanged
`507128a0` libraries reproduced the gap. The original 30 cases passed,
and case 30 ended without a completed application delivery.

`fragmentPayloadBytes` enables proactive fragmentation of locally
produced remote bundles above that payload size. The source checks the
record, identity and wire-byte budgets for the whole fragment set before
admitting it. The producer receives one result for the original ADU.
Each stored fragment uses the source and creation timestamp plus its
offset and payload length. A relay with `forwardFragments` enabled
validates and stores each fragment independently. Its UDP CLA paces
fragments through regular contacts as separate, unmodified bundles.
The source must choose a payload cap that leaves room for BP, UDP and
IPv4 headers along the configured route. The local producer accepts plain
ADUs, and credit transfer over fragments remains outside this profile.
[RFC 9171 §§4.2.7 and 5.8](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.8).

The [two-contact fixture](../../../../../tests/protocol/dtn/BundleContacts.test)
originates three one-byte fragments. It compares each forwarded wire
image with the received bytes and checks a single ADU delivery at
27.001768 s. Two controls exercise atomic refusal at the source's
record limit and an incomplete ADU when only the first fragment fits
the contact.

## Fragmentation and refragmentation at a relay

A relay with `forwardFragments` and a positive `refragmentPayloadBytes`
can split eligible nonlocal whole bundles and existing fragments above
that payload length on admission. The child offset adds the child's
position in its parent to the parent's offset in the original ADU.
For example, splitting an existing parent at offset 2 puts its second
byte at offset 3 in the original ADU. A child at absolute offset zero
copies all retained extensions in their original order. Every child
copies each block marked for replication. The copied bytes include the
canonical block number, flags, and existing checksum. The primary
and payload blocks are rebuilt with new checksums. The source,
creation timestamp, destination, lifetime, and total ADU length are
preserved. [RFC 9171 §§4.2.4 and 5.8](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.8).

The store verifies the exact coverage and block placement for the entire
replacement set and admits it atomically under its record, identity, and
serialized byte limits. The parent identity remains reserved through
expiry, so an accepted replay creates no additional children. Whole
bundles that require Previous Node attachment or pass through an enabled
security endpoint stay on the existing forwarding path.

The [new two-hop fixture](../../../../../tests/protocol/dtn/BundlePrivateFragmentRelay.test)
checks the literal UDP bundle bytes at the relay ingress, relay egress,
and destination ingress. It splits a whole `ABCDE` into children at
offsets 0, 2, and 4, then checks one complete application delivery. The
children occupy 89, 76, and 75 serialized bytes respectively. A relay
limited to 239 bytes forwards nothing and retains neither child bytes
nor a parent identity. The other cases check refragmentation of
`CDE` followed by `ABZ`, forwarding a whole bundle marked must-not-fragment,
and unchanged forwarding when the split limit is zero. A splittable
bundle reusing the identity of a stored must-not-fragment bundle causes
a conflict. The [contact fixture](../../../../../tests/protocol/dtn/BundleContacts.test)
continues to check that replaying three plain parents generates five
one-byte children in total, with a single delivery at 29.001768 s.
When the relay can store one record, it cannot admit either two-child
set and forwards only the final one-byte parent.

## Receive and refusal checks

The [independent vectors](../../../../../tests/protocol/dtn/PrivateFragmentVectors.h)
use a small independent CBOR encoder with the reflected Castagnoli
CRC-32C polynomial. The checksum is computed over each block with its
CRC value bytes set to zero. The standard input `123456789` yields `e3069283`. A separate vector uses
reflected CCITT CRC-16 for the opaque block, with `906e` for the same
standard input. The primary and payload in both sets carry
CRC-32C. An independent CBOR reader checked every block checksum in all
24 wire vectors. Recomputing a block's checksum after changing its data
lets the fixtures distinguish disagreement between valid fragments from
corruption on the wire. [Codec checks](../../../../../tests/unit/BundleEncoding_1.test) ·
[Atomic store checks](../../../../../tests/unit/BundleStore_1.test).

| [Native reassembly case](../../../../../tests/protocol/dtn/BundleReassembly.test) | Stimulus | Expected result |
| --- | --- | --- |
| 30 | Suffix first, overlapping prefix, and replays | First material wins and `ABCDE` is delivered once. Two replays are duplicates. Peak storage is 32 bytes and the agent has released the bytes before bundle expiry. |
| 31–32 | Different bytes in a replicated block or in first-fragment-only metadata, with valid CRCs | The incompatible fragment conflicts. The compatible material is sufficient for one delivery. |
| 33 | A retained first-fragment-only block arrives at nonzero offset | The unsupported placement is refused. Subsequent compatible material is delivered. |
| 34 | Extra private block requests removal | The extra block is removed without allocating its bytes. The adjusted fragment completes the ADU. |
| 35 | Extra private block requests deletion and removal | Deletion takes precedence. The fragment is refused and an intact replacement delivers. |
| 36 | The removable block's CRC is wrong | The fragment is rejected before the removal decision. An intact replacement delivers. |
| 37 | One byte less than the budget needed for offset zero | The prefix is refused, there is no delivery, and expiry releases the suffix's 19 bytes. |
| 38 | Competing assembly at lifetime equality (2.000 s), then a retry (2.002 s) | The old entry reserves capacity until the exclusive expiry tick (2.001 s). After expiry the retried prefix is admitted first, yielding `ABZDE`. |
| 39 | Service registers after complete assembly | The complete material is held until registration and delivered once at 1.5 s. |

## TCP convergence layer

Set `BundleTcpCla.allowBundleFragments` on both peers. Each transfer
carries one complete fragment bundle, potentially over several TCPCL
segments. A final XFER_ACK follows admission to local reassembly or
the relay store. Payload delivery still waits for complete ADU
coverage. A fragment that adds no material gets Completed. An assembly
or store capacity refusal gets No Resources. An invalid or disabled
fragment gets Not Acceptable. The receiver uses the same bounds and
replay state for both UDP and TCPCL input.

The [TCPCL fixture](../../../../../tests/protocol/dtn/BundleTcpSession.test)
exercises a native sender with three stored fragments, a receiver
with insufficient reassembly memory, and a receiver with fragment
support disabled. An independent wire peer sends offsets 2, 2, 4 and 0.
It checks three final acknowledgments and one Completed refusal.
The sink delivers `BCDEF` once. The existing TCPCL transfer MRUs and
session limits apply. TCPCL does not initiate reactive fragmentation.
[RFC 9171 §5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.9) ·
[RFC 9174 §5.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2).

## Profile boundary

The local handoff supplies the ADU to the application. The agent retains
private metadata only until delivery or expiry. The fragment path accepts
the existing plain profile and private block types 192–255. Each accepted
private block has CRC-16 or CRC-32C and is treated as opaque data. The
profile requires exact serialized agreement for replicas. Other extension types, absent private
block CRCs, secured fragments, and reconstruction of a serialized bundle
for BPSec validation after reassembly are outside the evidence. The
RFC Editor held the proposal about post-reassembly handling in §5.7 for
a document update. [Erratum 8377 disposition](https://mailarchive.ietf.org/arch/msg/dtn/2loCamUcMhk8c8wKyykm6BK3vfo/).

## Verification

The release and debug builds each passed five DTN unit fixtures, two
module fixtures, and 28 protocol fixtures, including all six private
relay cases and all 40 reassembly cases. The native gateway recovery
fixture then passed in both modes. It checks four cycles of store
exhaustion, expiry, contact replay, and loss and recovery of the direct
UDP sink. [Gateway recovery fixture](../../../../../tests/resilience/DtnGatewayRecovery.test).

Use both build modes to exercise the payload and resource checks in the
same native launcher, then run the gateway recovery scenario against
that build.

```sh
source ./setenv
for mode in release debug; do
    make -C src -j2 MODE="$mode" || exit
    MODE="$mode" tests/run-test --jobs 2 --keep-going --reuse-launcher --limit-ned \
        tests/unit/Bundle*.test tests/unit/LtpSegment_1.test \
        tests/module/BundleAgent_1.test tests/module/MarineDtnObservationSink_1.test \
        tests/protocol/dtn/*.test || exit
    MODE="$mode" tests/run-test --reuse-launcher --limit-ned \
        tests/resilience/DtnGatewayRecovery.test || exit
done
```
