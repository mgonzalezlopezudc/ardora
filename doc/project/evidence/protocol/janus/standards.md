# JANUS standards family

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Standards test procedure](https://github.com/mgonzalezlopezudc/inet/blob/ef94929e863362c38c09483343cd15b94ec61b4e/doc/project/guide/derive-tests-from-a-standard.md)

**ANEP-87 Edition A Version 2, 27 February 2024, is the sole governing publication.** NATO promulgated it under STANAG 4748. The letter on physical PDF page 3 supersedes Edition A Version 1. Use the [2024 statement catalog](../../standard/nato/anep-87-a-v2/catalog.md) for new claims.

ARDORA defaults to packet version 4 and Band A. The default receiver rejects other versions. With `mac.acceptLegacy`, the MAC also accepts a CRC-valid version 3 baseline and interprets its schedule using Annex E. Set `app.packetVersion=3` and `mac.transmitLegacy=true` to originate version 3 baselines. Annex E (PDF p. 107) preserves the interval functions. D.011.02 specifies versions 4–15. Applying its unencrypted generic text layout with a version 3 header and Annex E reservation is a **local compatibility extension**. It requires the chat service and the corresponding legacy options. No historical cargo interoperability is assumed. See the [edition decision](../../model/janus/edition-comparison.md).

## Physical-layer profile boundary

ANEP-87 Edition A Version 2 §§2.1.3–4 and §§2.1.6–8 (PDF pp. 18–23) determine the convolutional code, interleaver, hopping sequence and fixed preamble. Each baseline transmission carries its logical 64 bits and a symbol model with the 32 preamble slots followed by 144 interleaved data slots. The optional chip receiver compares signal and interference energy in each occupied slot. Its strict preamble check, erasure rule and rejection of equally likely Viterbi paths are model choices.

Section 2.1.11, Table III (PDF p. 25) defines the five frequency presets. Band B carries a recommendation to omit scheduling and cargo. Use plain baselines for this band. Section 2.1.7 permits dyadic extension of the data and preamble chips while preserving wake-tone duration. This model also keeps access windows, backoff slots and guard time at the reference rate. The [ledger](../../model/janus/coverage.md#physical-layer-exclusion-f16) distinguishes this symbol evidence from waveform conformance.

### Optional chip acquisition

Section 2.1.9 (PDF pp. 23–24) permits tapering each chip over its first and last 2.5 percent. With `transmitter.tukeyWindow`, the symbol model applies a Tukey amplitude window with α = 0.05. Integrating its square leaves 96.875 percent of the rectangular chip energy at equal peak power. The chip receiver integrates the taper over the overlapping part of each interfering chip. The medium retains the configured band-wide power for carrier sensing and threshold reception.

With `receiver.preambleAcquisition`, a chip receiver tests the 32 expected tones at the medium's arrival time. A hit requires matched energy to exceed the configured SNIR threshold times the sum of noise, interference and signal energy outside the candidate slot. The default requires 30 hits. The receiver then compares the two slots in each data hop and erases weak decisions. These are simulation policies.

With `modelDoppler`, the frequency multiplier for each JANUS arrival is (c − vᵣ)/(c − vₛ). The velocities are projections on the source-to-receiver direction, with source velocity sampled at transmission and receiver velocity at the reception decision. The propagation model supplies c. With `compensateDoppler`, the receiver tests scales from 0.98 through 1.02 in steps of 0.001 and selects the largest sum of matched energy fractions across the preamble. It uses this scale for the entire burst. The optional [acquisition fixture](../../../../../tests/protocol/janus/JanusAcquisition.test) checks both signs. The model retains the medium's arrival duration and separates desired energy from interference. It does not estimate an unknown arrival time or simulate continuous waveform samples.

## Optional Generic Text Chat

With `enableChatCargo`, Band A also accepts unencrypted 8-bit 011-02 cargo as specified in Annex D Table XXIX. The [profile and evidence](../../../../../audit/conformance-current/janus.md) distinguish the transmitted chip sequence and recovered bytes from the whole-packet acoustic decision. The baseline-only profile remains the default.

## Source identity

Use the local file `ardora-standards/source/nato/ANEP-87 EDA V2 E.pdf`, SHA-256 `dc198a479157a891abe87987180ed2969647b24ed7644f2091b7790d84111549`. All 108 pages are indexed as `anep-87-a-v2`. Page numbers in the catalog include front matter. From the project root run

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
XXVI–XXVII describe requested settings. By default the station records these settings. With secondary receivers configured, it can also select JANUS Band C or E. The examples on D-32 do not define a response codec here.


The optional station or responding Annex D peer reply uses the private ARDORA-ENV1 format over 011-02 chat. Each requested quantity contributes one depth and one measurement. The [interpretation notes](../../model/janus/annex-interpretations.md) explain why this reply is private and which fields remain unresolved.

## Annex D applications

The [dedicated endpoints](../../../../../examples/janus/README.md#annex-d-exchanges)
use the [shared codec](../../../../../src/ardora/linklayer/janus/JanusAnnexD.cc)
for 25 class/type pairs. Each layout applies to a version 4 baseline.
Cargo has its own CRC and must fit the announced reservation. A listener
can inspect decoded integers through `annexFieldsReceived` and the complete
logical packet through `annexReceived`.

| Class and types | Implemented behavior and limits |
| --- | --- |
| 000-01 through 08 | Position, atmosphere, combined and other emergency reports use the emergency queue request. A responding sensor links 07 to 06 by CRC. For traps the heading and pseudo-XML identify 08, while the table repeats 06. ARDORA uses 08. |
| 002-08 | One to eight contacts, with absolute coordinates in the API and differences on the wire after the first. Each representable position emits an AIS Class A report on `underwaterAisPosition`. Forwarding to a VHF transmitter requires a separate application. |
| 008-50 | All ten fields at bits 23–32 and the requested physical settings are exposed. For supported BATHY and VELO requests, either a station or a dedicated peer can activate an initially idle secondary receiver for selector 12 (Band C) or 13 (Band E). The control radio stays on its original band. The other requested settings remain data. No WMO reply is generated. |
| 011-01 through 04 | SMS length follows the reservation. SMS supports 8-bit ASCII, 7-bit ASCII, six-bit text with zero reserved for padding, and UTF-8. Generic and acknowledged text support ASCII. Types 03 and 04 support individual and cumulative acknowledgments for one sequence of up to 32 addressed messages. A negative reply resolves only the named message. The Annex D service does not retransmit. |
| 012-00 through 03, 50 through 54 | Each SALSA peer proposes its lowest common physical and network identifiers. The requester waits for the configured number of distinct neighbours and one mask per busy response. It joins only if the proposals agree, keeping its proposed address when free or selecting the lowest free address across all masks and neighbour addresses. Types 50 and 52 can elicit 51, and a mark can elicit a snap. Type 54 carries five CCITT-2 characters and the switch flag. The 51 layout follows Table XXXIX's eight-bit request CRC and reserved padding where the pseudo-XML differs. |
| 013-00 | A reservation without cargo occupies the channel under the ordinary reservation policy. An optional MAC policy applies the largest active source-level reduction to permitted transmissions at their start. A whole-band request or any positive overlap with the configured JANUS band affects the entire burst. Threshold, single-request and own-activity indications remain decoded fields. |
| 017-00 | Transport of the 27-bit ciphertext, five-bit IV and two-bit epoch. The codebook and TUBcipher are external. |

The following simulation choices affect interoperability.

* Tables XXXI and XXXIII describe a modulo-32 message counter but also mark 31 as an error in the value column. The sequence profile follows the counter description. A receiver tracks contiguous IDs separately for each sender and type from a configured initial ID. A gap elicits a specific acknowledgment. Filling it can acknowledge several messages at once. There is no epoch to distinguish reused IDs.
* The SALSA neighbour mask in D.012.02 carries neither a sender nor a request reference. Use one negotiation at a time with staggered responses. An unrelated or repeated mask while a busy response is pending can be mistaken for its mask.
* Table XLIII defines the emission-control fields. The overlap and maximum-reduction rules are local policy. Ordinary transmissions still defer during the reservation. An emergency beginning inside it can proceed at reduced power. A 20 dB request scales power by 0.01 until the exclusive reservation end.

For encrypted chat, supply the already protected body, including protected
controls and padding, as `annexOpaqueHex`. For externally coded clear 011-04
text, supply just the padded encoded text and set the control fields separately.
The codec adds the cargo CRC. It cannot verify the meaning of opaque data.

The Tx/Rx bit reflects `mac.transmitOnly`. A transmit-only station still
senses channel energy but ignores incoming deliveries and schedules.
The forwarding flag advertises capability. It does not install a forwarding
rule. The [passband checks](../../../../../audit/janus/README.md#band-a-passband-checks)
exercise an offline receiver separately from the simulator.
