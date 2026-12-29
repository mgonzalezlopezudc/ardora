# JANUS standards family

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Standards test procedure](https://github.com/mgonzalezlopezudc/inet/blob/ef94929e863362c38c09483343cd15b94ec61b4e/doc/project/guide/derive-tests-from-a-standard.md)

**ANEP-87 Edition A Version 2, 27 February 2024, is the sole governing publication.** NATO promulgated it under STANAG 4748. The letter on physical PDF page 3 supersedes Edition A Version 1. Use the [2024 statement catalog](../../standard/anep87-av2/catalog.md) for new claims.

ARDORA implements packet version 4 only. Band A is the default. The Table I notes describe how to interpret other packet versions. ARDORA rejects them before delivery, scheduling or forwarding. See the [edition decision](../../model/janus/edition-comparison.md).

## Physical-layer profile boundary

ANEP-87 Edition A Version 2 §§2.1.3–4 and §§2.1.6–8 (PDF pp. 18–23) determine the convolutional code, interleaver, hopping sequence and fixed preamble. Each baseline transmission carries its logical 64 bits and a symbol model with the 32 preamble slots followed by 144 interleaved data slots. The optional chip receiver compares signal and interference energy in each occupied slot. Its strict preamble check, erasure rule and rejection of equally likely Viterbi paths are model choices.

Section 2.1.11, Table III (PDF p. 25) defines the five frequency presets. Band B carries a recommendation to omit scheduling and cargo. Use plain baselines for this band. Section 2.1.7 permits dyadic extension of the data and preamble chips while preserving wake-tone duration. This model also keeps access windows, backoff slots and guard time at the reference rate. The [ledger](../../model/janus/coverage.md#physical-layer-exclusion-f16) distinguishes this symbol evidence from waveform conformance.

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


The optional station reply uses the private ARDORA-ENV1 format over 011-02 chat. Each requested quantity contributes one depth and one measurement. It does not encode a WMO report or negotiate the requested modem settings.
