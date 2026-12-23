# RFC 9174 selected statements

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** RFC9174-* · **Stands on:** [BPv7 profile](../../protocol/bpv7/standards.md)

[RFC 9174](https://www.rfc-editor.org/rfc/rfc9174.html) supplies these selected checks. The [feature map](../../protocol/bpv7/features.md) identifies their scope.

| ID | Source | Checkable statement |
| --- | --- | --- |
| RFC9174-SESSION | §§4.2–4.7, 6.1 | Peer contact and session initialization precede transfer. Check negotiated parameters and match a termination request with its reply in a normal close. The cleartext fixture does not establish §7.11 TLS support. |
| RFC9174-TRANSFER | §§5.2.2–4 | For accepted segments, acknowledge the transfer ID and cumulative data length. Refusal is distinct from acknowledgment of the complete transfer. |
