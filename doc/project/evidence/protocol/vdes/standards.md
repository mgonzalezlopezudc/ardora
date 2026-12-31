# VHF Data Exchange System standards

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** —

[ITU-R M.2092-2, February 2026](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en) defines the common architecture and waveform parameters, ASM, terrestrial VDE and satellite VDE. Its six annexes are indexed in the [M.2092-2 catalog](../../standard/itu/r-m2092-2/catalog.md).

See the [M.1371-5 decisions](../../standard/itu/r-m1371-5/catalog.md) and [simplex numbering example](../../standard/itu/r-m1084-5/catalog.md) for the scope of the dependencies. Use the edition named by each clause for AIS-derived procedures. Annex 3 §4.3.6 cites M.1371 without an edition for intentional slot reuse. ARDORA selects [M.1371-5 Annex 2 §4.4.1](https://www.itu.int/rec/R-REC-M.1371-5-201402-S/en) for that procedure. Annex 3 §1 explicitly cites M.1371-5 Annex 7 for optional carrier sensing. Annex 4 §4.5 cites M.1371-5 §3.3.7 in Annex 1, but the section appears in Annex 2. The co-located AIS model has its own [M.1371-6 catalog](../../standard/itu/r-m1371-6/catalog.md).

The [ITU Radio Regulations, 2024 edition](https://www.itu.int/pub/R-REG-RR-2024), Appendix 18, assigns ASM1 and ASM2 to 161.950 and 162.000 MHz. [IMO resolution MSC.593(111)](https://wwwcdn.imo.org/localresources/en/KnowledgeCentre/IndexofIMOResolutions/MSCResolutions/MSC.593(111).pdf), annex §2.1 item .3 (PDF p. 4), recommends the order AIS position and safety traffic, ASM, VDE-TER, then VDE-SAT. The [IMO catalog](../../standard/imo/msc-593-111/catalog.md) records that recommendation. The ship profile applies the broader M.2092-2 Annex 1 §2.6 order to all AIS, ASM and VDE transmissions and uses the IMO order within VDE.

For the common terrestrial and satellite turbo encoder, M.2092-2
§A2-1.2.4.1 footnote 1 specifies [ETSI EN 302 583 V1.2.1 §5.3.1](https://www.etsi.org/deliver/etsi_en/302500_302599/302583/01.02.01_60/en_302583v010201p.pdf#page=15).
Its constituent transfer functions agree with §A2-1.2.4.2.
The termination reference in §A2-1.2.4.4 omits the edition. The [encoder checks](../../model/vdes/qualification.md#how-is-each-encoder-stage-checked)
use [V1.2.1 §5.3.2](https://www.etsi.org/deliver/etsi_en/302500_302599/302583/01.02.01_60/en_302583v010201p.pdf#page=16)
for the order of the two constituent encoders and the meaning of the
copy counts. M.2092-2 Table 4 selects the data and tail patterns for
each Link ID. Tables 5 and 6 supply their counts, including VDES-specific
rows that cannot be selected by nominal rate alone.

For [segments packed into one short message](../../model/vdes/qualification.md#where-does-the-crc-go-when-one-message-contains-three-segments),
ARDORA reads the datagram in §A2-1.2.5 as the contents of one packet.
Figure 43 shows several segments inside one short message. Section
A4-4.6 and Figure 24 place the CRC after the messages and any padding
in that packet. Section A4-4.10 refers the calculation to Annex 2.
This interpretation leaves open whether a transfer spanning packets
requires an additional datagram check.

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

The ASM and satellite VDE radios use packet-level reception and represent each supported Link ID by its information capacity, bandwidth, symbol rate and burst duration. They model band, power, interference and successful or failed packet reception. The optional `encodeBits` setting adds [transmitter bit sequences](../../model/vdes/qualification.md#what-bits-reach-the-transmitter) without changing airtime or reception. The following limits apply to waveform conformance.

| Audit finding | Source and excluded behavior | Retained packet-level scope |
| --- | --- | --- |
| F19 (V01) | M.2092-2 A2-1.2.4, A3-3.5 and A3-3.7. The profile stops before modulation and waveform reception. | The [optional encoder](../../model/vdes/qualification.md#how-is-each-encoder-stage-checked) covers coded and uncoded ASM bit sequences, including the published Link 5 example. |
| F20 (V64) | M.2092-2 A5-2.5.2 and A6-5. The recommended ability to detect multiple overlapping satellite bulletin waveforms using direct sequence spreading, with detection capability dependent on the satellite modulation and coding scheme. | Packet receptions under time and power overlap, bulletin identity and resource configuration after successful packet decoding. |

The optional training detector uses the two sequences in §A5-2.5.2, Table 62. The [allocation comparison](../../model/vdes/qualification.md#can-another-satellite-change-an-active-transfer) assumes each satellite keeps one code across its bulletin and grants. A code mismatch can then exclude a grant after packet reception, although a match cannot establish satellite identity. The optional arrival-time check assumes synchronized slots and a known bound on propagation delay changes since the bulletin. Both checks default to off. The delay bound is a scenario choice.

F19 concerns normative transmitter requirements. F20 concerns the recommended receiver detection capability. For F19, the next comparison follows the verified bit sequences into the transmitted symbols. For F20, it requires independently identified spread bulletin signals with controlled relative powers and offsets, observing each signal's detection before packet decoding and satellite selection. The [coverage ledger](../../model/vdes/coverage.md#physical-layer-exclusions-f19-and-f20) describes the implementation and evidence for the selected abstraction. Neither an encoded logical message nor a decoded bulletin establishes the excluded waveform behavior.

## Optional ASM carrier sensing

Set `*.station.mac.carrierSense = true` on an [ASM MAC](../../../../../src/ardora/linklayer/vdes/asm/AsmMac.ned)
to sense the selected channel before autonomous terrestrial broadcasts
(Messages 0 and 2). The default is off. The scheduler retains its usual
candidate selection and probability draw. Fixed, scheduled and addressed
access keep their existing timing.

For a selected candidate, the [power measurement](../../../../../src/ardora/linklayer/vdes/asm/AsmCarrierSense.h)
uses the peak received power from 833 µs up to, but excluding, 1,979 µs
after slot start. The threshold is 10 dB above the lowest measured
power on that channel in the last minute, limited to −107 through −7 dBm
as printed in M.1371-5 Annex 7 §4.3.1.3. A stronger signal causes a
`carrierBusy` event and deferral. Reservations still apply.

The [scheduler](../../../../../src/ardora/linklayer/vdes/asm/AsmMacAccess.cc)
starts a clear transmission at 2,083 µs. At 9,600 symbols per second,
248 symbols take about 25.833 ms. The resulting 27.916 ms interval
extends about 1.25 ms beyond the 26.667 ms slot. ARDORA conservatively
requires both slots to be available and charges both against the slot
allowance and quiet time. This is a model choice for combining the AIS
timing with a full ASM Link 1 burst. The cited documents do not specify
this two-slot treatment. The [fixture](../../../../../tests/protocol/vdes/M13715AsmCarrierSense.test)
checks the detection window and actual Message 2 departures. It leaves
the broader Annex 7 station procedures unqualified.
