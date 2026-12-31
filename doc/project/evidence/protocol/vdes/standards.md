# VHF Data Exchange System standards

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** —

[ITU-R M.2092-2, February 2026](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en) defines the common architecture and waveform parameters, ASM, terrestrial VDE and satellite VDE. Its six annexes are indexed in the [M.2092-2 catalog](../../standard/itu/r-m2092-2/catalog.md).

Use the edition named by each clause for AIS-derived procedures. Annex 3 §4.3.6 cites M.1371 without an edition for intentional slot reuse. ARDORA selects [M.1371-5 Annex 2 §4.4.1](https://www.itu.int/rec/R-REC-M.1371-5-201402-S/en) for that procedure. Annex 3 §1 explicitly cites M.1371-5 Annex 7 for optional carrier sensing. Annex 4 §4.5 cites M.1371-5 §3.3.7 in Annex 1, but the section appears in Annex 2. The co-located AIS model has its own [M.1371-6 catalog](../../standard/itu/r-m1371-6/catalog.md).

The [ITU Radio Regulations, 2024 edition](https://www.itu.int/pub/R-REG-RR-2024), Appendix 18, assigns ASM1 and ASM2 to 161.950 and 162.000 MHz. [IMO resolution MSC.593(111)](https://wwwcdn.imo.org/localresources/en/KnowledgeCentre/IndexofIMOResolutions/MSCResolutions/MSC.593(111).pdf), annex §2.1 item .3 (PDF p. 4), recommends the order AIS position and safety traffic, ASM, VDE-TER, then VDE-SAT. The [IMO catalog](../../standard/imo/msc-593-111/catalog.md) records that recommendation. The ship profile applies the broader M.2092-2 Annex 1 §2.6 order to all AIS, ASM and VDE transmissions and uses the IMO order within VDE.

The [training and Link ID comparison](../../model/vdes/qualification.md#training-and-link-identification)
uses the Table 1 satellite syncword for ASM Link 4 and keeps the
16-symbol Link ID field in Table 7. The [baseband comparison](../../model/vdes/qualification.md#ideal-baseband) checks alternating phase at the mapper and in sampled pulses. The Table 62 bulletin detector has a separate role in
satellite VDE grant selection.

For CRC-32, ARDORA follows M.2092-2 §A2-1.2.5 and H.222.0 Annex A.
The [Link 5 comparison](../../model/vdes/qualification.md#which-crc-32-procedure-does-ardora-verify)
explains why V2E-097 covers this procedure while V2E-112 retains the
question about the V.42 reference.

Follow the [feature map](features.md) to the [checks](checks.md) and [fixture map](../../model/vdes/coverage.md#standalone-fixture-map).

## Satellite grant coordination

For V5S-036 the [two-satellite profile](../../model/vdes/qualification.md#coordinated-satellite-grants)
requires the network to prevent indistinguishable competing grants.
Visible satellites have distinct SS0 and SS1 assignments for bulletins
and allocations. This assumption limits the assessment of addressed
sessions under Annex 5 §3.13. In the [single-satellite comparison](../../model/vdes/qualification.md#cancellation-and-replacement-with-outstanding-data),
a late competing request can move the original Link 21 transfer to a new
channel. Message 12 announces the replacement before Message 13 ends
the old allocation.

## Segment transfers

The [terrestrial comparison](../../model/vdes/qualification.md#terrestrial-segment-types-and-transactions)
selects unsigned data segments. The first locally generated 14-bit ID
is `initialSegmentSequence`, default 0. A shore station can send to two
peers concurrently. Relayed segments preserve their original ID.
The [satellite comparison](../../model/vdes/qualification.md#satellite-fragment-boundaries)
uses addressed pair A transfers on Links 21 and 25. The fragment
capacity includes the segment header in the data to be transported.

## Terrestrial bulletin authentication

The ship's only modeled signature verifier checks terrestrial bulletins
under M.2092-2 §A4-4.15. A configured certificate directly pins a P-256
public key. ARDORA signs the test vectors over the network-order source
ID, controller ID and version followed by the received Table 43 fields
through the six-byte fingerprint. This byte selection is a simulation
assumption. The verifier expects a 64-byte IEEE P1363 signature and
uses SHA-256. The [receiver checks](../../model/vdes/qualification.md#which-signed-bulletins-change-mobile-access)
cover this profile. Certificate distribution, chain validation, revocation
and outgoing signing fall outside it. Satellite bulletin fragments
carry signature bytes without verifying them.

## Physical-layer profile boundary

ASM Link 4 supports [explicit satellite Message 2 broadcasts](../../model/vdes/qualification.md#which-broadcast-can-use-satellite-asm).
For shared VDE-SAT Link 28, the [footprint check](../../model/vdes/qualification.md#how-does-pointing-affect-the-shared-downlink)
uses peak transmit antenna gain with the declared minimum range and
elevation. The separate operator power ceiling applies to conducted power.

The ASM and satellite VDE radios use packet-level reception and represent each supported Link ID by its information capacity, bandwidth, symbol rate and burst duration. They model band, power, interference and successful or failed packet reception. The optional `encodeBits` setting adds [transmitter bit sequences](../../model/vdes/qualification.md#what-bits-reach-the-transmitter) without changing airtime or reception. The optional `encodeBaseband` setting also retains the ideal symbols and pulse-shaped samples for ASM and terrestrial VDE. It implies bit encoding and defaults to off.

| Audit finding | Source and excluded behavior | Retained packet-level scope |
| --- | --- | --- |
| F19 (V01) | M.2092-2 A2-1.2.4, A3-3.5 and A3-3.7. The profile includes separate sampled ramps and excludes radiated accuracy and waveform reception. | The [optional encoder](../../model/vdes/qualification.md#how-is-each-encoder-stage-checked) covers coded and uncoded ASM bit sequences, including the published Link 5 example. |
| F20 (V64) | M.2092-2 A5-2.5.2 and A6-5. The recommended ability to detect multiple overlapping satellite bulletin waveforms using direct sequence spreading, with detection capability dependent on the satellite modulation and coding scheme. | Packet receptions under time and power overlap, bulletin identity and resource configuration after successful packet decoding. |

The optional training detector uses the two sequences in §A5-2.5.2, Table 62. The [allocation comparison](../../model/vdes/qualification.md#can-another-satellite-change-an-active-transfer) assumes each satellite keeps one code across its bulletin and grants. A code mismatch can then exclude a grant after packet reception, although a match cannot establish satellite identity. The optional arrival-time check assumes synchronized slots and a known bound on propagation delay changes since the bulletin. Both checks default to off. The delay bound is a scenario choice.

F19 concerns normative transmitter requirements. F20 concerns the recommended receiver detection capability. For F19, [separate traces](../../model/vdes/qualification.md#ramp-timing-and-scrambled-spectrum) check the ramp intervals. Measuring the combined radiated envelope remains open. For F20, it requires independently identified spread bulletin signals with controlled relative powers and offsets, observing each signal's detection before packet decoding and satellite selection. The [coverage ledger](../../model/vdes/coverage.md#physical-layer-exclusions-f19-and-f20) describes the implementation and evidence for the selected abstraction. Neither an encoded logical message nor a decoded bulletin establishes the excluded waveform behavior.
