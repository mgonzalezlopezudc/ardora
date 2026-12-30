# VHF Data Exchange System standards

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** —

[ITU-R M.2092-2, February 2026](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en) defines the common architecture and waveform parameters, ASM, terrestrial VDE and satellite VDE. Its six annexes are indexed in the [M.2092-2 catalog](../../standard/itu-r-m2092-2/catalog.md).

Use the edition named by each clause for AIS-derived procedures. Annex 3 §4.3.6 cites M.1371 without an edition for intentional slot reuse. ARDORA selects [M.1371-5 Annex 2 §4.4.1](https://www.itu.int/rec/R-REC-M.1371-5-201402-S/en) for that procedure. Annex 3 §1 explicitly cites M.1371-5 Annex 7 for optional carrier sensing. Annex 4 §4.5 cites M.1371-5 §3.3.7 in Annex 1, but the section appears in Annex 2. The co-located AIS model has its own [M.1371-6 catalog](../../standard/itu-r-m1371-6/catalog.md).

The [ITU Radio Regulations, 2024 edition](https://www.itu.int/pub/R-REG-RR-2024), Appendix 18, assigns ASM1 and ASM2 to 161.950 and 162.000 MHz. [IMO resolution MSC.593(111)](https://wwwcdn.imo.org/localresources/en/KnowledgeCentre/IndexofIMOResolutions/MSCResolutions/MSC.593(111).pdf), annex §2.1 item .3 (PDF p. 4), recommends the order AIS position and safety traffic, ASM, VDE-TER, then VDE-SAT. The [IMO catalog](../../standard/imo-msc-593-111/catalog.md) records that recommendation. The ship profile applies the broader M.2092-2 Annex 1 §2.6 order to all AIS, ASM and VDE transmissions and uses the IMO order within VDE.

Follow the [feature map](features.md) to the [checks](checks.md) and [fixture map](../../model/vdes/coverage.md#standalone-fixture-map).

## Physical-layer profile boundary

The ASM and satellite VDE radios use packet-level reception and represent each supported Link ID by its information capacity, bandwidth, symbol rate and burst duration. They model band, power, interference and successful or failed packet reception. The following waveform requirements and recommendations are explicitly excluded from the simulation conformance claim.

| Audit finding | Source and excluded behavior | Retained packet-level scope |
| --- | --- | --- |
| F19 (V01) | M.2092-2 A2-1.2.4, A3-3.5 and A3-3.7. Forward error correction, interleaving and scrambling for the selected ASM modes, including scrambling without forward error correction. | Logical data and CRC, Link ID capacities and RF burst durations, reception under configured thresholds. |
| F20 (V64) | M.2092-2 A5-2.5.2 and A6-5. The recommended ability to detect multiple overlapping satellite bulletin waveforms using direct sequence spreading, with detection capability dependent on the satellite modulation and coding scheme. | Packet receptions under time and power overlap, bulletin identity and resource configuration after successful packet decoding. |

The optional training detector uses the two sequences in §A5-2.5.2, Table 62. The [allocation comparison](../../model/vdes/qualification.md#can-another-satellite-change-an-active-transfer) assumes each satellite keeps one code across its bulletin and grants. A code mismatch can then exclude a grant after packet reception, although a match cannot establish satellite identity. Detection is disabled by default.

F19 concerns normative transmitter requirements. F20 concerns the recommended receiver detection capability. For F19, acceptance of a future waveform profile requires independent coded, interleaved and scrambled bit vectors for each selected ASM mode, including the scrambling-only case. For F20, it requires independently identified spread bulletin signals with controlled relative powers and offsets, observing each signal's detection before packet decoding and satellite selection. The [coverage ledger](../../model/vdes/coverage.md#physical-layer-exclusions-f19-and-f20) describes the implementation and evidence for the selected abstraction. Neither an encoded logical message nor a decoded bulletin establishes the excluded waveform behavior.
