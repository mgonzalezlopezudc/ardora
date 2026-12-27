# JANUS standards family

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Standards test procedure](https://github.com/mgonzalezlopezudc/inet/blob/ef94929e863362c38c09483343cd15b94ec61b4e/doc/project/guide/derive-tests-from-a-standard.md)

**ANEP-87 Edition A Version 2, 27 February 2024, is the sole governing publication.** NATO promulgated it under STANAG 4748. The letter on physical PDF page 3 supersedes Edition A Version 1. Use the [2024 statement catalog](../../standard/anep87-av2/catalog.md) for new claims.

ARDORA implements packet version 4 only, with Band A timing. The Table I notes describe how to interpret other packet versions. ARDORA rejects them before delivery, scheduling or forwarding. See the [edition decision](../../model/janus/edition-comparison.md).

## Physical-layer profile boundary

ARDORA selects a packet-level baseline profile for protocol, timing and channel-access studies. The radio carries the 64 logical baseline bits, including the CRC, through a modeled acoustic band. It accounts for 32 preamble chips and 144 encoded data chips in the duration calculation. Reception uses either the configured SNIR threshold or the whole-packet error probability model.

Waveform generation and decoding are explicitly outside this profile (audit F16). ANEP-87 Edition A Version 2 §2.1.3 requires the rate-1/2 convolutional code with eight initial zero bits, §2.1.4 specifies the interleaver permutation (depth 13 for a baseline), and §2.1.6 specifies the fixed frequency-hop sequence and tone selection. These normative waveform requirements (J03, J04 and J07) are excluded from the simulation conformance claim. The modeled chip counts describe airtime only. The profile neither produces those encoded bits and hops nor recovers information from them on reception.

Acceptance for the selected abstraction compares independent baseline bytes and CRC, modeled RF timing and observable packet delivery. Extending the scope to waveform conformance requires an independent comparison of the encoder output, interleaved bit sequence and chip frequencies on an asymmetric payload, including receiver recovery of the original bits. See the [coverage ledger](../../model/janus/coverage.md#physical-layer-exclusion-f16) for the corresponding implementation and test evidence.

## Optional Generic Text Chat

With `enableChatCargo`, Band A also accepts unencrypted 8-bit 011-02 cargo as specified in Annex D Table XXIX. The [profile and evidence](../../../../../audit/conformance-current/janus.md) distinguish the transmitted chip sequence and recovered bytes from the whole-packet acoustic decision. The baseline-only profile remains the default.

## Source identity

Use the local file `ardora-standards/ANEP-87 EDA V2 E.pdf`, SHA-256 `dc198a479157a891abe87987180ed2969647b24ed7644f2091b7790d84111549`. All 108 pages are indexed as `anep-87-a-v2`. Page numbers in the catalog include front matter. From the project root run

```bash
lookup=.agents/skills/ardora-standards/scripts/lookup
"$lookup" janus status
"$lookup" janus get clause 2.1.1
"$lookup" janus get clause B
"$lookup" janus get clause C
```

Check the actual PDF for equation exponents and table columns. Table I notes on p. 17 distinguish the packet versions. Use Chapter 2 for channel access and physical timing, Annex A for classes and Annex D for published applications. Section 2.2.3 cites STANAG 1475 for coexistence. This profile makes no separate underwater telephone conformance claim.

## Optional offshore environmental request

Use Annex D application 008-50 on printed pages D-32–D-34 (PDF 72–74).
Table XXV totals 34 application bits. The pseudo-XML on D-34 lists only
33 because it skips the AIS Position Report at bit 26. Follow Table XXV,
including bit 26 even when zero. WMO1 remains at bit 27. Class 8, type 50
and schedule off select this interpretation of Table I.

ARDORA's Band A requester sets bit 23 (XXX) to zero and sends no cargo.
The station accepts BATHY, VELO or both. It records an empty or additional
selection separately as unsupported. These are local choices. A baseline
with a bad CRC fails before selection. Preserve the raw physical configuration,
sound velocity, time and channel model, including special codes. Tables
XXVI–XXVII describe requested settings. Decoding them does not switch
modems. The examples on D-32 do not define a response codec here.
