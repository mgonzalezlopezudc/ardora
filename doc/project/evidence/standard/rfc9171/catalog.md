# RFC 9171 selected statements

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** RFC9171-* · **Stands on:** [BPv7 profile](../../protocol/bpv7/standards.md)

[RFC 9171](https://www.rfc-editor.org/rfc/rfc9171.html) supplies these selected checks. The [feature map](../../protocol/bpv7/features.md) identifies their scope.

| ID | Source | Checkable statement |
| --- | --- | --- |
| RFC9171-WIRE | §§4.1–4.3 | A received bundle has a primary block first and a single payload block last. Block numbers are unique. Check CRCs when present. The selected codec imposes additional encoding limits. |
| RFC9171-FORWARD | §§4.4.2–3, 5.4–5.5 | On forwarding, account for residence time in Bundle Age and advance a present Hop Count. Age exceeding the effective lifetime expires the bundle. Equality alone does not. |
| RFC9171-FRAGMENTATION | §§4.2.4, 5.8 | Fragment offsets are relative to the original ADU. Copy extensions to the first fragment and include flagged blocks in every fragment. Recompute the primary and payload checksums for their new contents. |
| RFC9171-REASSEMBLY | §5.9 | For matching source and creation timestamp, require continuous coverage of the application data unit before reassembly. Fragment count alone cannot show completion. |
| RFC9171-REPORT | §§5.1, 5.7, 6.1.1 | When delivery reporting is requested and enabled under local policy, report delivery to the report-to endpoint. Administrative records cannot themselves request status reports. |
