# ARDORA conformance review of 30 December 2026

The development build has **421 verified mandatory decisions out of 746**,
up from 407 at `01f0e479`. Each verdict applies to the roles, inputs and
observable behavior in the [ledger](observations.csv). This review combines
evidence from successive builds. It makes no claim of product certification.

| Mandatory decisions | Verified | Partial | Conditional | Pending review | Outside profile |
|---|---:|---:|---:|---:|---:|
| At the start | 407 | 131 | 89 | 1 | 118 |
| After review | 421 | 124 | 82 | 1 | 118 |

The remaining in-scope work comprises [124 partial checks](partial-checks.csv)
and [83 checks without observations](mandatory-checks.csv). Of the latter,
82 depend on a configuration or service, while BP5-006 calls for a
deployment decision about the risk of generating status reports. Across all
levels of obligation, the review added observations for 61 decisions,
including 15 newly verified permissions and 11 newly verified recommendations.

## A bundle can be retained after an attempt ends

A forwarding node needs to distinguish a stored copy from an attempt to
send it. The [lifecycle experiment](../../evidence/model/dtn/lifecycle.md)
starts with concurrent local and remote requests before contact opens.
Dispatch pending identifies the initial decision. Forward pending takes
over while the remote bundle waits for transmission. After the last TCP
attempt ends, the copy can remain in storage without either hold.

[Three duplex controls](../../evidence/model/dtn/mandatory.md#failure-during-a-duplex-transfer)
exposed two separate errors. The original TCP adapter lost both failure
indications when a connection broke. The first correction still allowed a
new transfer to displace an unfinished receive ID during shutdown, missed
a truncated first segment and left a forwarding hold after terminal failure.
Runs 53–55 check the corrected paths. Their assertions distinguish the
two directions, identify the adapter and inspect the retained copy.

The [TLS controls](../../evidence/model/dtn/mandatory.md#paired-tls-evidence)
also distinguish rejection of a certificate carrying only an unrelated
URI from acceptance of a later matching IPN identity in the same name list.
For BP4-052, the [IANA scheme registry](https://www.iana.org/assignments/bundle/bundle.xhtml#bundle-protocol-uri-scheme-types)
points to [RFC 9171](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.5.1)
for both assigned schemes. The updated IPN definition and encoding are in
[RFC 9758](https://www.rfc-editor.org/rfc/rfc9758.html#section-6).
The registry inspection is separate from tests of the endpoint codec.

## Radio evidence and remaining limits

| Profile | Discriminating observation | Limit |
|---|---|---|
| [VDES](../../evidence/model/vdes/qualification.md) | Compare all 14 implemented Link ID dimensions and the actual satellite access and announcement messages. Track duplex feedback on the opposite physical channel. | Dimensions do not establish waveform encoding. Of 149 open mandatory VDES decisions, 82 have partial evidence and 67 depend on a selected profile. |
| [AIS](../../evidence/model/ais/qualification.md) | Change peer synchronization quality, inspect selected slot phase, bound Class B CS airtime and observe three daily reporting intervals. | Five mandatory decisions remain partial, including foreign fixed reservations and application-level acknowledgements. |
| [JANUS](../../evidence/model/janus/qualification.md) | Move the interferer across both edges of band A and check power, busy state and actual departure. | The result covers the selected adaptive sensing configuration. |

## Source and applicability review

Eleven of the original 30 source questions now have explicit ARDORA
interpretations. The [inventory](../../evidence/standard/inventory/README.md)
keeps the conflicting readings in each qualification field. Ten require
further profile checks. For V4A-053, the duplex fixture directly compares
the two legs described in A4-4.17. Among the [19 remaining questions](source-questions.csv),
TC5-048 concerns the conflict between reserved-bit clearing and flag echo in
RFC 9174 §5.2.3. [Erratum 8770](https://errata.rfc-editor.org/eid8770/)
addresses interrupted transfers in §5.2.2 and does not settle that question.

The [exclusion review](exclusions.csv) groups all 722 exclusions by the
change that would make them relevant. For example, an ASM source retry
does not exercise the terminal counter of a repeater forwarding a received
ASM message. Introducing that role calls for a positive forwarding control
just below the terminal count. The group review preserves each decision's
[original applicability rationale](../../evidence/standard/inventory/applicability.csv).

## Reproduction and negative controls

Use the [campaign commands](README.md#reproduce-and-maintain-the-register)
with OMNeT++ 6.5.0 and INET 4.8.0. The suite selects 2,903 native runs
across 163 fixtures plus eight paired and fourteen independent TLS cases
per mode. The full-suite logs carry individual fixture and library hashes.
The DTN cases were replayed separately after the final lifecycle correction.

Run the following command in the same environment with a fresh output directory.

```bash
python3 doc/project/enforcement/campaign_controls.py /tmp/ardora-controls
```

All four mutations produced the expected rejection in release and debug.
The AIS control changes the transmitted manufacturer ID, JANUS moves one
interferer inside the band, VDES changes the expected Link ID 32 capacity
by one byte and BPv7 delays injection by 100 ms. The script requires the
specific failed comparison in each log. It tests these assertions and
does not estimate a mutation score for the entire implementation.
