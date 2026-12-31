# RFC 9758 selected statements

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** RFC9758-* · **Stands on:** [BPv7 profile](../../../protocol/bpv7/standards.md)

[RFC 9758](https://www.rfc-editor.org/rfc/rfc9758.html) supplies these selected checks. The [feature map](../../../protocol/bpv7/features.md) identifies their scope.

| ID | Source | Checkable statement |
| --- | --- | --- |
| RFC9758-IPN | §§3–6 | Encode IPN as URI code 2 with a packed two-item or a three-item array of unsigned integers. Decode both representations to allocator, node and service values and compare those values, accounting for special addresses. Wire preservation is an additional relay policy. |
