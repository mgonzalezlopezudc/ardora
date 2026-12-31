# Which VDES decisions depend on the operating profile?

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [VDES standards](../../protocol/vdes/standards.md), [Source questions](../../../audit/campaign/source-questions.csv), [Mandatory checks](../../../audit/campaign/mandatory-checks.csv)

The [current encoder checks](qualification.md#how-is-each-encoder-stage-checked)
cover V2E-056, V2E-098, V3L-069, V3L-130 and V3W-011 in the selected
modes. This leaves 50 mandatory VDES decisions conditional. The table
below preserves the earlier classification.

Seven of the original 55 conditional mandatory decisions have a trigger in the
packet model. Another 23 have at least one observable step when the
optional bit encoder runs. Thirteen require waveform observations and
twelve need a different mode, station or configuration. These counts
classify the triggers at revision `59230c4a`. They give no additional
verification credit.

The nine source questions below remain open in [ITU-R M.2092-2,
February 2026](../../standard/itu/r-m2092-2/catalog.md). Page numbers
count physical PDF pages. A profile choice defines a reproducible
comparison where the text leaves alternatives.

## Which interpretation should a comparison use?

| Decision and source | Comparison in this profile | Clarification needed |
|---|---|---|
| V2E-112 · A2-1.2.5, p. 22, footnote 4 and A3-8(b–c) | Use the MSB-first CRC-32 with an all-ones initial register and no final complement. Link 5 gives `5af2947c`. The [existing comparison](qualification.md#which-crc-32-procedure-does-ardora-verify) reports `1b561f74` in V.42 (2002) frame order. | Identify the intended V.42 edition and clause and whether equivalence includes ordering and finalization. The cited 1996 Annex A concerns 16-bit checks. |
| V2M-047 · A2-1.2.8, pp. 28–29 | [Terrestrial feedback](../../../../../src/ardora/linklayer/vdes/ter/VdeTerLinkQuality.cc) clips 40 + 4 × symbol SINR in dB to 0–255 and rounds to nearest, ties upward. At 0.124, 0.125 and 0.126 dB expect 40, 41 and 41. Truncation gives 40 throughout. | Specify the quantizer and tie rule separately from saturation below −10 and above 53.75 dB. |
| V3A-061 · A3-4.5.3, pp. 43–44, Figure 16 and Table 19, p. 47 | Target at least eight initial candidates. Use the fractional start probability 100/N percent, giving 12.5% for eight. A draw of 12.25% distinguishes this from a cap of 12%. | Resolve note 2’s six candidates and negative maximum against note 1, the positive maximum of 12 and the formula. Specify rounding or clipping. |
| V3L-050 · A3-3.2, Table 16 and Figure 15, p. 38 | Compare the open intervals at 300 Hz resolution bandwidth. At absolute offsets 8, 16, 25 and 62.5 kHz the inner/outer limits in dBc are 0/−25, −60/−60, −70/−70 and −70/unspecified. Leave exact endpoints unscored. | Specify inclusion and equality at the four breakpoints, especially the vertical step at 8 kHz. |
| V3W-024 · Table 25, p. 57, A3-7.5, 7.7 and 7.9, pp. 59–63 | Use random access (RATDMA) for unreserved nonperiodic Messages 2, 4 and 6. Treat fixed access (FATDMA) at configured shore stations separately under A3-4.5.3. | State for each message whether the table's fixed option also overrides the individual random-access rule on a designated mobile grant. |
| V5R-019 · A5-2.1.1, pp. 110–112, Figures 44–45 | At surface UTC zero, uplink departures at zero arrive at approximately +2 and +10 ms. Relative to the satellite reference at +2 ms these are 0 and +8 ms. Downlink departures at −2 ms arrive at 0 and +8 ms. [The MAC](../../../../../src/ardora/linklayer/vdes/sat/VdeSatMac.cc) allows delays through 3,000 km divided by light speed from nominal departure. | Specify the reference epoch and absolute receive gate for the prose range 2–8 ms. An 8 ms spread alone cannot define both endpoints. |
| V5R-067 · A5-2.5.1, p. 119, footnote 10 | Leave Link 20 spreading unscored. Differential indices 0–3 select one-based columns 1, 3, 5 and 7 under the printed equation. Only four columns are described. The pinned PDF lists zero embedded files with `pdfdetach`. | Obtain the CPA and CPE angle files, column layout and a worked sample for index 3. Downlink SS0 and SS1 are separate sequences. |
| V5R-098 · A2-1.2.9, pp. 29–30 and A5-2.10, p. 123 | Under continuous alternation a diagonal start stays diagonal at positions 0, 2268 and 4536. An axial start stays axial. An odd spacing of 2269 would flip either start at the first repeat. | Supply a phase reference and repeated syncword vector explaining the stated two patterns at even spacing. Changing the index origin alone preserves parity. |
| V5W-047 · Table 72 field 7, p. 138 and A5-3.14, pp. 155–156 | [Link 20](../../../../../src/ardora/linklayer/vdes/sat/VdeSatSlotMap.cc) enumerates complete five-slot random access bursts, carrying the search across blocks. An interval of one gives four starts at offsets 0, 5, 10 and 15 in a sufficiently long block. Exclude the guard. | State whether offsets such as 1 or 4 are legal for nondefault intervals or shorter burst modes. The explicit default list does not settle those cases. |

### Which equipment guidance applies beyond service priority?

**V1-022** is a design recommendation under item 8, p. 6. The archived
[IMO resolution MSC.593(111)](https://wwwcdn.imo.org/localresources/en/KnowledgeCentre/IndexofIMOResolutions/MSCResolutions/MSC.593(111).pdf) identifies
additional shipborne functions. Annex §2.1, p. 4, covers AIS protection,
communication directions, independent service disablement, reduced power
and temporary satellite suppression in addition to priority. Compare
these separately wherever the corresponding controls exist. A startup
switch alone cannot demonstrate temporary suppression upon shore command.

For the equipment review, §2.3 footnote 6 on p. 5 points to SN.1/Circ.289
and the IALA ASM reference list. Section 4.2 footnote 7 identifies the
IEC 61162 series for external interfaces. Section 7.1 on p. 6 cites
IEC 61162-460 and IEC 63154 for networked equipment. Select the applicable
interface, messages and editions and obtain the referenced texts before
assessing those provisions. The local IMO text identifies the dependencies
but does not supply the IEC or IALA specifications.

## Which mandatory conditions can arise?

The [example configurations](../../../../../examples/vdes/omnetpp.ini)
use packet radios with one shore controller at most. The table also
identifies conditions reachable in dedicated fixtures or by changing
workloads. The [encoder comparison](qualification.md#how-is-each-encoder-stage-checked)
uses `encodeBits = true`, which defaults to false. The [mode list](../../../../../src/ardora/physicallayer/wireless/vdes/VdesPhyMode.cc)
and [encoder](../../../../../src/ardora/physicallayer/wireless/vdes/VdesTransmissionBits.cc)
determine which Table 4 rows and Table 6 termination patterns can run.

| Activation | Decision IDs | Evidence boundary |
|---|---|---|
| Packet checksums | V2E-092, V2E-098 | Each supported information block ends in a CRC. A segment split over multiple bursts does not demonstrate a multisegment datagram. Link 20 activates CRC-16. Equivalence needs the ETSI EN 301 545-2 procedure cited on p. 22. |
| ASM channel selection | V3L-025 | Table 15, p. 37, specifies a 25 kHz channel grid at both settings. The fixed 161.950 and 162.000 MHz centres are two grid steps apart. The modeled 16 kHz bandwidth cannot establish selectable spacing. |
| Terrestrial segment headers | V4A-181, V4A-193 | [Type and transaction checks](qualification.md#terrestrial-segment-types-and-transactions) cover the unsigned service and overlapping shore downlinks to two vessels across rollover. Same-peer overlap, relayed IDs and signed segments are separate cases. |
| Satellite transfers | V5W-075, V5W-095 | The [fragment boundaries](qualification.md#satellite-fragment-boundaries) exercise start and end without continuation on uplink 21 and downlink 25. [Production feedback](qualification.md#cancellation-and-replacement-with-outstanding-data) sets field 5 to zero for cancellation and replacement while 12 uplink fragments remain outstanding. |
| Optional training and Link ID bits | V2E-030, V2E-031, V2E-033, V2E-034, V2E-036, V2E-037 | [All 64 unmasked words](qualification.md#training-and-link-identification) match Table 2. Ten bursts check both training labels and the first Link ID symbol at position 27. |
| Optional scrambling and ASM fields | V2E-049, V2E-109, V3L-066, V3L-069, V3L-130, V3W-011 | Compare bit order on all enabled modes. ASM Links 1–3 append ten zeros before scrambling. Links 4–7 use forward error correction. The [Link 1 spectrum check](qualification.md#ramp-timing-and-scrambled-spectrum) compares all 128 symbol bins and MSB-first labels. Radiated performance remains open. |
| Optional turbo encoder | V2E-053, V2E-054, V2E-056, V2E-059, V2E-060, V2E-061, V2E-062, V2E-065, V2E-066 | Table 4, pp. 18–19, applies to Links 4–7, 11, 17, 19–21, 25, 28 and 32. [Both branches](constituents.md) are checked before puncturing. The standalone encoder also covers the other 19 rows. Link 28 uses four separate blocks. |
| Optional termination patterns | V2E-079, V2E-083, V2E-086 | [Six termination clocks](qualification.md#turbo-termination) match for all eight configured patterns. The standalone puncturer exercises all 22 rows, including three copies. Table 6 prints one pattern per row. |
| Ideal baseband | V2E-046, V2M-006, V2M-012, V2M-051, V2M-053, V2M-060, V2M-066, V3L-008 | [Sampled ASM and terrestrial VDE](qualification.md#ideal-baseband) check mapping and filtering. The symbol blocks have no incomplete final labels. |
| Satellite waveform | V2E-039, V2M-021, V2M-025, V2M-029, V2M-034 | Satellite VDE waveform generation remains open. Use [mode-specific Link ID lengths](campaign.md) and retain the conflict with A2-1.2.3.4. |
| Standalone coding | V2E-068, V2E-080, V2E-081, V2E-082 | [Link 34](constituents.md) emits no tail. The three worked tail patterns apply to standalone coding. No radio mode selects plain 0, 1 or 2. |
| Transmitter ramp | V2E-021, V2E-050, V3L-139 | [Sampled ramps](qualification.md#ramp-timing-and-scrambled-spectrum) check duration, levels and separation from training. |
| Other terrestrial profiles | V4A-183, V4A-198, V4W-046, V4W-047, V4W-123 | Segment signing, coordination between controllers and simplified terrestrial terminals are absent. Bulletin verification is separate. [Message 90](../../../../../src/ardora/linklayer/vdes/ter/VdeTerResourceMessageSerializer.cc) writes capability value 2. The satellite simplified-terminal setting does not set terrestrial bit 4. |
| Other satellite modes | V5W-102, V5W-113, V5W-115 | Uplink data uses Link 21 only. Moving logical channels keeps the same Link ID. Random access uses Link 20 only, so no additional Link ID enables Types 37 or 38. |

The [remaining service comparisons](service-boundaries.md) identify
the missing station roles, controller behavior and satellite traffic
modes for the next campaign.

## Which frequencies do the two bulletin channels use?

The [2024 Radio Regulations, Appendix 18](../../standard/itu/radio-regulations-2024-volume-2/sources.csv)
list channel 1024 at 157.200 MHz and 2024 at 161.800 MHz (PDF p. 333,
RR18-001 and RR18-002). Both carry note w. The
[channel fixture](../../../../../tests/protocol/vdes/M20922VdeTerTbbChannels.test)
selects one leg per run. Its [transmission observer](../../../../../tests/protocol/vdes/VdeTerBulletinTestSupport.h)
compares the actual center frequency with a literal value and requires
four fragments, types 20, 21, 21 and 22, at 25 kHz bandwidth. This
checks the frequency definitions on scripted transmissions. It leaves
V4A-018 partial because the assignment in M.2092-2 A4-4.13 has conflicting
word order and the injected board comes from a test helper. The check
makes no finding about authorization under note w.
