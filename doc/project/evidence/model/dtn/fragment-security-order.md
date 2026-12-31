# Retained BPSec operations and fragment reassembly

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 profile](../../protocol/bpv7/standards.md), [profile review](profile-review.md)

A ten-field primary can occur when a fragment retains a BIB targeting
block zero. A bounded candidate profile would protect a whole bundle
that permits fragmentation, then retain that BIB on every fragment by
setting the block replication flag before protection. The BIB carries
the security results for the original bundle. Each fragment carrying
that primary-targeted BIB can omit the primary CRC under the exception
in RFC 9171 §4.3.1. A suffix lacking such a BIB requires a nonzero
primary CRC. RFC 9171 §5.8 changes the fragment primary flags and adds
the extent. It copies whole extension blocks and splits the payload.
RFC 9172 §5.2 expressly prohibits adding a BIB or BCB to a bundle
already marked as a fragment. A payload-targeting BCB must be replicated
on every fragment under RFC 9172 §3.8.
[RFC 9171 §§4.3.1 and 5.8, PDF pp. 21 and 30](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1) ·
[RFC 9172 §§3.8 and 5.2, PDF pp. 15 and 22](https://www.rfc-editor.org/rfc/rfc9172.html#section-5.2)

The full-scope HMAC-SHA-384 BIB binds the primary for both targets.
For target zero, its input is the scope, BIB header fields, and original
primary. For target one, its input is the scope, original primary,
payload header fields, BIB header fields, and the complete canonical
CBOR byte string containing the payload. A fragment changes the primary
array and the payload byte string. Once the material extents cover the
ADU, the destination can reconstruct the original canonical fields for
security processing, keeping the received primary blocks immutable.
Reassembly under RFC 9171 §5.9 supplies the complete payload. Original
canonical-field reconstruction is a rule of this candidate profile.
RFC 9172 §5.2 leaves coordination of security with fragmentation to
other mechanisms or encapsulation. A profile that also carries a BCB over the payload
would assemble ciphertext first and authenticate and decrypt it before
checking any BIB that also targets the payload.
[RFC 9171 §§4.3.1 and 5.9, PDF pp. 21 and 31](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.9) ·
[RFC 9172 §§4–5.2, PDF pp. 19–22](https://www.rfc-editor.org/rfc/rfc9172.html#section-4) ·
[RFC 9173 §§3.7–3.8 and 4.7, PDF pp. 10–12 and 19](https://www.rfc-editor.org/rfc/rfc9173.html#section-3.7)

## Native boundary

The [test](../../../../../tests/protocol/dtn/BundleFragmentSecurityOrder.test)
starts with two literal fragments with ten-field primaries and byte-identical
copies of a BIB targeting the primary and payload. Python `hmac` generated
the results over the original fragmentable primary and ADU `aa bb cc`
before the payload was split into `aa` and `bb cc`, using key bytes
`00` through `2f`. A second serialized suffix changes `bb cc` to `bb cd`
and replaces the payload block's independently calculated CRC-32C
`704bfee1` with `9f7b95f8`. Its primary and complete BIB, including the BIB
CRC, are byte-identical to those of the original suffix. The ordinary
codec checks the block CRCs and classifies all three fragments as
unsupported and unvalidated. The protected decoder refuses all three
before invoking the test security adapter.

The reference check uses the fixed extents to restore the original
canonical fields. With the original suffix, OpenSSL verifies both
retained results. With the modified suffix, the primary result still
verifies and the reconstructed `aa bb cd` fails the payload result.
The marked primary fails both checks even with the complete payload.
The incomplete payload also fails its check with the original primary.
The standalone fixture passed in release mode.

The current [`BundleEncoding`](../../../../../src/ardora/applications/dtn/BundleEncoding.cc)
requires CRC-32C on both primary and payload in plain fragments.
Its whole-bundle protection path requires the must-not-fragment flag,
and its BIB uses block flags zero. Its protected reader requires those
same flags and limits protection to whole bundles. The
[`BundleProtocolAgent`](../../../../../src/ardora/applications/dtn/BundleProtocolAgent.cc)
opens protected input before ordinary admission and excludes reassembly
and fragment forwarding in a security-enabled agent. The reference
check exercises the canonical inputs and order. The production paths
still leave protected fragment emission and acceptance open for BP4-090
and BP6-048.

The next implementation check would carry two fragments from a
fragmentable whole with the replicated two-target BIB through actual
origin, relay and destination paths. Compare the fragment wire and
retained BIB against independent bytes, then send the suffix first and
require exactly one application delivery after the gap closes and both
results verify. Repeat with the modified suffix and require the CRC
checks to pass and BIB verification to prevent delivery. Apply
reassembly limits before holding unverified material and check release
on failure or expiry.
