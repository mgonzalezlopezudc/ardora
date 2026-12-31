# RFC 9172 selected statements

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** RFC9172-* · **Stands on:** [BPv7 profile](../../../protocol/bpv7/standards.md)

[RFC 9172](https://www.rfc-editor.org/rfc/rfc9172.html) supplies these selected checks. The [feature map](../../../protocol/bpv7/features.md) identifies their scope.

| ID | Source | Checkable statement |
| --- | --- | --- |
| RFC9172-BLOCKS | §§3–4 | Identify each target by an existing, unique bundle block number. Include at least one target and emit one result entry per target in the same order. Encode the context identifier as an unsigned CBOR integer. A Block Integrity Block (BIB) cannot target a BPSec security block and uses authentication or error detection. A Block Confidentiality Block (BCB) targeting the payload sets the replication-in-every-fragment flag. Apply the specified canonicalization before computing or verifying results. |

The [origination checks](../../../model/dtn/origination.md#security-blocks-at-origination)
compare emitted bytes and destination outcomes for the configured
whole-bundle profiles. The producer selects from fixed target lists for the
primary and payload blocks.
