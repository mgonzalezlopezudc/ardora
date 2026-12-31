# VDES packet-mode and access qualification

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [VDES standards](../../protocol/vdes/standards.md), [Mandatory VDES checks](mandatory.md), [VDES profile review](campaign.md)

This qualification compares the modeled Link IDs with their burst dimensions in
ITU-R M.2092-2 (February 2026), then follows an uplink resource request and a short
acknowledgment onto the satellite radio path. The Link ID lookup tells the model
how much information fits in a burst and how long it occupies the channel. The
access probes show whether those bursts appear at the protocol's allotted times
and carry the expected bytes. The two new fixtures and the two cited ASM
access fixtures passed in debug and release. Page numbers below refer to
physical PDF pages.
[Edition and archive pin](../../standard/inventory/sources.csv)

## Link ID dimensions and waveform limits

The packet-mode fixture compares each mode's channel bandwidth, information
capacity, symbol rate, total burst symbols and scheduled slots with Tables 7–11.
For each mode it divides total symbols by symbol rate and checks that the
resulting airtime fits in the allotted slots. That distinction matters for
satellite Link ID 20. Its 263 symbols at 2,100 symbols/s give about 125.24 ms,
inside the five TDMA slots that reserve 133.33 ms. The two terrestrial 100 kHz
modes 17 and 19 occupy the same interval and carry 234 and 702 information
bytes, respectively. A test of airtime alone could miss their interchange.
[Mode dimensions fixture](../../../../../tests/protocol/vdes/M20922VdesModeDimensions.test)

| Mode family | M.2092-2 table and pages | Link IDs in the lookup comparison | Scope |
|---|---|---|---|
| ASM | Table 7, pp. 23–24 | 1–7 | Terrestrial ASM and satellite Message 2 on Link 4 |
| Terrestrial VDE | Table 8, pp. 24–25 | 11, 17, 19 | 25 kHz bulletin mode and both modeled 100 kHz modes |
| Satellite VDE uplink | Table 9, pp. 25–26 | 20, 21 | Five-slot access and single-slot data |
| Satellite VDE data downlink | Table 10, pp. 26–27 | 25, 28 | 50 kHz exclusive and 100 kHz shared profiles |
| Satellite VDE short downlink | Table 11, pp. 27–28 | 32 | 15-slot burst and 39-byte information block |

The comparison establishes packet dimensions for V2M-003, V2M-009, V2M-016,
V2M-027 and V2M-033 within the listed selections. The requirements also
describe modulation and coding. Waveform evidence must inspect the symbol
stream and its spectrum, including the applicable root-raised-cosine roll-off
and spreading. Table 8 marks Link IDs 12–16 and 18 as optional future
configurations and reserves 35–38 for radionavigation. Rejection of the latter
already has a separate selector fixture. Mandatory requirements for waveform
families outside the modeled lookup remain subject to their own applicability
review. [Reserved terrestrial modes fixture](../../../../../tests/protocol/vdes/M20922VdeTerReservedModes.test)

The general satellite-field omission in A2-1.2.3.4, p. 15, conflicts with the
mode-specific accounting. Table 9 explicitly assigns zero Link ID symbols
to uplink 20 and 16 to 21–24, while Table 10 assigns zero to its downlink
family. In Link ID 21, subtracting 28 ramp symbols, 27 sync symbols and
556 net symbols from 627 leaves 16. Table 7 labels ASM Link ID 4 as satellite
and leaves the same 16-symbol field after subtracting its ramps, syncword
and net symbols. Use the mode-specific tables to construct a waveform
oracle and retain the general statement as an edition discrepancy
(V2E-040 and V2M-018). The mode lookup checks the format index, which is also
needed when the burst omits the field. [Annex 2 Link ID discussion](campaign.md#reading-a-link-id-in-the-packet-model)

## ASM retries and satellite transfers

The seven fixtures in this section passed in debug and release. Some
runs deliberately reproduce a conflicting
satellite allocation or check rejection of an unsupported radio mode.
These controls identify the limits of each assessed configuration.

### Can another satellite change an active transfer?

In [PeerIsolation](../../../../../tests/protocol/vdes/M20922VdeSatPeerIsolation.test)
the ship hears two bulletins on the same frequency, selects satellite 2
and requests a 3,000-byte uplink on pair A. Satellite 2 grants logical
channel 7. Both satellites can address the same ship and session, so
the receiver needs a way to distinguish their control messages. Section
A5-3.13 item 6 (p. 152, V5S-036) limits each addressed session to one
ship and one satellite. Simply freezing the first grant would prevent
the selected satellite from reallocating resources under §A5-3.2
(pp. 125–126).

A Type 13 withdrawal carries a satellite identifier (Table 82). A Type 12
allocation omits it (Table 76), but the ship can sometimes rule out a
different downlink. In the fixed-code profile each satellite uses the
same training sequence, SS0 or SS1, for its bulletin and grants. With
correlation enabled, the ship records a code only when all six selected
bulletin fragments have the same unique detection at burst start. It
ignores a Type 12 whose detected code differs from that record.

| Run | Control received by the ship | Observed outcome |
|---|---|---|
| 0 | Satellite 1 sends a Type 13 withdrawal. | The ship ignores it and satellite 2 delivers the original bytes. |
| 1 | Satellite 2 sends the withdrawal. | The ship stops after 30 fragments and reports failure at withdrawal reception. |
| 3–4 | Satellite 1 grants channel 6. The ship detects distinct codes in either order. | The ship starts on channel 7 at slot 5790. Satellite 2 delivers all 3,000 bytes once. |
| 2, 5–6 | Satellite 1 grants channel 6. Both satellites use SS0 (2, 5) or distinct codes with detection off (6). | The ship starts at slot 5700 and sends 42 fragments three times on channel 6. Neither satellite delivers by 198 s. |
| 7, 11 | Satellite 2 changes the allocation to channel 6. | All 42 fragments move to slots 5700–5741. The observation ends before feedback. |
| 8–10 | Repeat runs 2, 5 and 6 with a 1 µs delay tolerance. | The ship retains channel 7 and satellite 2 delivers all 3,000 bytes once. |
| 12–13 | Equal path lengths (12) or a 2 µs tolerance (13) with detection off. | The competing grant redirects all three attempts to channel 6. |
| 14 | The selected satellite recedes at 1 m/s and changes the allocation. | The ship uses channel 6 for all 42 fragments before feedback. |
| 15, 17 | A rival moves with the selected satellite (15) or stays 20 km off the original vertical (17). | Both competing grants redirect all three attempts to channel 6. |
| 16 | The rival remains 30 km off the original vertical. | The ship retains channel 7 and the selected satellite delivers 3,000 bytes once. |
| 18–19 | Two co-located satellites recede at 1 m/s. Satellite 2 (18) or satellite 1 (19) sends the same replacement with a 250 ns receiver tolerance. | Both move all 42 fragments to slots 5700–5741 before feedback. |
| 20 | The static rival from run 17 sends the same replacement at the tighter tolerance. | The ship retains channel 7 and satellite 2 delivers all 3,000 bytes once. |

Runs 3–5, 7, 9 and 14–20 use a normalized correlation threshold of 0.9. A
second optional check compares the grant's arrival offset from its
nominal transmit time with the offset measured on the last fragment
of the selected bulletin. The selected satellite is 600 km above the
ship. Moving the other satellite 20 km sideways adds about 333 m to
its path, or 1.11 µs at light speed. That difference exceeds 1 µs but
falls inside 2 µs. Run 11 checks that the tighter tolerance still
allows a legitimate reassignment under §A5-3.2.

Runs 14–17 use SS0 on both paths and a 1 µs tolerance. The 1 m/s
radial speed is a sensitivity input. At the first grant the selected
path has lengthened by about 142 m since time zero. The static 20 km
offset now falls inside the tolerance relative to the selected bulletin.
At 30 km the excess delay still exceeds it. The probe checks each
grant's measured delay against its path at departure.

A delay check can isolate the selected satellite only if the tolerance
covers its own delay drift and excludes every otherwise matching rival.
In runs 18–20 the last bulletin fragment leaves at slot 4575 and the
replacement at slot 5325, 20 s apart. The selected path lengthens by
20 m, well within the roughly 75 m allowed by 250 ns. The static rival's
path exceeds the bulletin path by about 211 m. This explains why the
tighter tolerance rejects the rival in run 20 while preserving the
legitimate change in run 18.

Runs 18 and 19 change only the transmitting radio. The probe verifies
the departure separately, then checks the same 35 allocation bytes,
valid checksum, SS0 observation and exact arrival time at the ship.
No timing threshold can accept one of those grants and reject the other.

### Coordinated satellite grants

V5S-036 is verified for a coordinated pair of visible satellites.
The network assigns distinct fixed training codes to overlapping
downlinks and each satellite uses its assigned code for both bulletin
and grants. This is a configuration assumption. The simulation does
not negotiate assignments or guarantee that a network will enforce them.

In runs 21–24 both paths coincide and move at 1 m/s. The ship uses
`bulletinCorrelation = 0.9` and `allocationDelayTolerance = 250ns`.
The selected satellite uses SS0 in 21–22 and SS1 in 23–24. The rival
uses the other code. In each pair the channel 6 replacement has the
same allocation bytes and arrival time regardless of sender.

- In 21 and 23 the rival sends the replacement. The ship keeps
  channel 7. Only the selected satellite delivers the 3,000 bytes,
  exactly once.
- In 22 and 24 the selected satellite sends it. All 42 fragments
  depart on channel 6 in slots 5700–5741. These runs end before
  feedback and establish acceptance of the change only.

The shared-code cases 18–19 remain counterexamples outside this
profile. A network that allows indistinguishable conflicting grants
cannot rely on the receiver to enforce this isolation.

Both thresholds default to zero, which disables the corresponding check.
The timing comparison assumes synchronized transmissions and bounded
delay variation since the bulletin. On a moving path, an undersized
tolerance could reject the selected satellite's own grant. Neither
matching delays nor matching Table 62 codes establish identity. The
[receiver](../../../../../src/ardora/linklayer/vdes/sat/VdeSatMac.cc)
uses no simulator transmitter identity to decide which grant to accept.

### Which ship receives a forwarded segment?

For V5S-020 the [relay fixture](../../../../../tests/protocol/vdes/M20922VdeSatRelay.test)
follows an addressed transfer through the two sessions in §A5-3.13
(pp. 150–152). Ship 244001001 offers 900 application bytes. Adding the
four-byte segment header gives 904 bytes, which take 13 uplink fragments
at 73 bytes each and two downlink fragments at 578 bytes each. The
satellite grants the first transfer to the source ship and the second
to the destination. Each fragment retains both original endpoint IDs.

Runs 0 and 1 choose ship 244001002 or 244001003. Both transfers receive
acknowledgments and only the selected destination delivers the original
bytes, exactly once. In run 2 the destination is 244001004. The uplink
still succeeds, but the [relay](../../../../../src/ardora/applications/vdes/VdeSatSegmentRelay.ned)
reports the missing route and issues no downlink allocation. This
distinction matters when interpreting a successful send at the source.
The test covers a single satellite with configured routes and no
concurrent downlink to the recipient.

### How many guards separate the two directions?

[MixedGuards](../../../../../tests/protocol/vdes/M20922VdeSatMixedGuards.test)
offers the same 1,900-byte downlink and 170-byte uplink under two pair A
plans (V5A-073). The assignments in the announcement interval starting
at slot 3780 put downlink data on logical channel 3 and uplink data on
channel 7 or 6. Both plans schedule downlink first, as required by
§A5-3.8. Expanding each received bulletin gives guard positions 809,
1529 and 2249 within the minute. The test independently checks that no
nominal RF burst occupies these positions and verifies both deliveries.

Moving the uplink down one channel leaves the direction order unchanged.
Reversing the order would add a change from uplink to downlink under
§A5-3.6. The allocator does not schedule that reversal, so its additional
cost is a prediction from the rule.

### Which packet boundaries can the model verify?

[BoardVectors](../../../../../tests/protocol/vdes/M20922VdeSatBoardVectors.test)
checks all six bulletin fragments, including twelve channel numbers,
independently varied descriptors and the same two-byte version in the
bulletin and MAC control. [Structure](../../../../../tests/protocol/vdes/M20922VdeSatStructure.test)
checks the 25-byte Type 13 history, fixed control lengths and the payload
boundaries of short messages and fragments. The invalid lengths have
fresh checksums, so checksum rejection alone cannot satisfy the test.
A declared payload ending in byte 35 also checks that the receiver
preserves a user byte identical to the padding marker.

Together with [Modes](../../../../../tests/protocol/vdes/M20922VdeSatModes.test),
these vectors verify V5A-033 and V5A-034 for the supported packet formats.
The profile uses a single message with any required fill and a final
checksum per block. The comparison excludes unsupported Types 37 and 38,
signature validation and the modulated waveform.

### Which transmissions consume the extra 22 slots?

[MixedRetries](../../../../../tests/protocol/vdes/M20922AsmMixedRetries.test)
compares both ASM channels independently (V3T-020 and V3T-021). A scheduled
broadcast sends two blocks twice. Both passes carry the repeat flag, the
same session identifier and identical application bits. The receiver
delivers one copy. For the addressed message that follows, the receiving
MAC retains only block seven from the initial chain. Its negative
acknowledgment identifies the remaining blocks.

| Requested retry slots | Result on each channel |
|---|---|
| 21 | The sender transmits all requested blocks and the receiver delivers once. |
| 22 | The complete retry still fits in the same rolling minute as both broadcast passes and the original addressed chain. |
| 23 | No retry starts. The sender reports failure and the receiver delivers no incomplete data. |

In the final pair, 47 single-slot broadcasts follow the four scheduled
broadcast slots. The 51st ordinary slot waits until the oldest slot is
exactly 2,250 slots old. This separates broadcast repetition from the
extra allowance for addressed retransmissions in §A3-5.3. The profile
sends one scheduled repeat. The individual and scheduled addressed loss
controls exercise the three-retry ceiling.

### Which broadcast can use satellite ASM?

M.2092-2 §A3-7.3 restricts encapsulated AIS (Message 0) to terrestrial
links. [MessageZeroMode](../../../../../tests/protocol/vdes/M20922AsmMessageZeroMode.test)
checks that the encoder accepts a 72-bit AIS Message 8 on Link 1 and
refuses the same Message 0 specifically on Link 4 (V3W-027). Changing
only the prefix would also give the wrong length. A second negative
control therefore pads the header and AIS message to 920 bits and adds
the valid CRC `e5cc b827`. The Link 4 decoder rejects this block too.

Table 28 permits Message 2 on Link 4. In the
[radio test](../../../../../tests/protocol/vdes/M20922VdesTransmissionBits.test)
a receiver 600 km away decodes the full 864 application bits, including
the 16-bit identifier. Tables 7 and 24 give 952 information bits after
adding the header and CRC. Puncturing leaves 1,269 bits, followed by
11 termination bits. The 691-symbol burst occupies about 72 ms of the
three reserved slots. This is a scripted packet transfer at 161.95 MHz.
The terrestrial ASM MAC continues to use Link 1 for these broadcasts.
Satellite access scheduling and other satellite ASM messages remain
outside this comparison.

### How does pointing affect the shared downlink?

The [pointing test](../../../../../tests/protocol/vdes/VdeSatPointing.test)
uses a 12.5 W Link 28 transmitter and an INET cosine antenna with a
60° beam width and a peak gain of four. These are scenario choices.
The satellite changes pointing at 160 and 220 s. The three angles
relative to the ship are 0°, 20° and 40°, giving effective isotropic
radiated powers (EIRP) of about 50, 42.93 and 26.91 W. A one-metre
feed offset avoids an undefined direction to co-located test radios.

The operator must protect terrestrial coverage even when the beam
points directly at a receiver. ARDORA therefore bounds EIRP using the
transmit antenna's maximum gain for every pointing direction. For a
declared minimum elevation of 65°, the §A1-2.1 limit is −133.5 dBW/m²
per 4 kHz at a vertical dipole. The central 4 kHz contains 4/72 of
the modeled Link 28 power. Since flux decreases with squared range,
quadrupling EIRP doubles the minimum safe range from 575,715.22 m
to about 1,151,430.44 m. Run 0 declares 1,151,430 m and selects exclusive
Link 25. Run 1 declares one metre more and permits shared Link 28.

For each shared burst the probe compares actual received power with
the directional free-space prediction at a terrestrial monitor near
80° elevation and 1,200 km range. It checks the spectral power in
4 kHz windows spaced 1 kHz apart against independent integration and
compares the peak with the −132 dBW/m² limit. Both runs carry three
satellite segments alongside 24 terrestrial transmissions. V5R-026
covers this conservative footprint model. Its range and elevation
bounds come from the scenario, and a zero minimum range disables
the footprint check.

## What bits reach the transmitter?

Set `encodeBits = true` on [VdesTransmitter](../../../../../src/ardora/physicallayer/wireless/vdes/VdesTransmitter.ned)
to retain two sequences on each INET transmission. The information bits
include the MAC padding and CRC, before forward error correction (FEC).
The output contains the scrambled channel bits and, for ASM and terrestrial VDE
bursts, the synchronization and coded Link ID fields. The packet's
one-byte ASM or terrestrial VDE Link ID selects the mode and never enters the CRC.
The receiver still makes its decision from packet-level signal quality.

The [departure fixture](../../../../../tests/protocol/vdes/M20922VdesTransmissionBits.test)
sends the same 24 bursts with this option disabled and enabled. Both
runs check packet bytes and airtime at a fixed test frequency. In the
enabled run every information bit must match the [independent vectors](../../../../../tests/protocol/vdes/VdesInformationVectors.h),
most significant bit first, including each CRC octet (V2E-041, V2E-042,
V2E-047 and V2E-105). Leaving one byte unused produces zero on ASM
Link 1, Message 81 on terrestrial VDE and Message 35 on satellite links
21, 25, 28 and 32. Link 20 accepts seven or ten message bytes, so the
seven-byte paging response exercises three padding bytes and CRC-16.

The [terrestrial handoff](../../../../../tests/protocol/vdes/M20922VdeTerLiveHandoff.test)
also checks both Link 17 blocks carrying a 300-byte transfer. The first
carries 211 application bytes, while the second carries 89 and needs
126 padding bytes. Their trailers are `f92300f7` and `d40e5d14`.
The [satellite fragment runs](../../../../../tests/protocol/vdes/M20922VdeSatFragmentCrc.test)
compare Link 21 encoder inputs with the captured blocks and independently
check their contents and CRCs.

For V4W-059, each terrestrial VDE burst adds 54 synchronization bits
and 32 coded Link ID bits to its data channel. The last column counts
bits presented for mapping. Ramp and guard intervals carry no labels.

| Link ID | Information bits | Punctured data bits | Termination bits | Channel fill | Total bits |
|---|---:|---:|---:|---:|---:|
| 11 | 432 | 864 | 10 | 0 | 960 |
| 17 | 1,872 | 3,744 | 10 | 0 | 3,840 |
| 19 | 5,616 | 7,488 | 12 | 8 | 7,594 |

The [reference calculation](../../../../../tests/protocol/vdes/vdes_bits.py)
takes a Link ID and a hexadecimal information block through the CRC on
each input line. It uses the Table 3 codewords and computes a fingerprint
over every mapped bit. Table 8 gives the Link 19 fill count. The model
and reference both assume eight zeros after termination and before
scrambling, so agreement cannot establish that placement independently.

For ASM Link 5, the fingerprint covers all 394 scrambled data bits in
[M.2092-2](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en) §A3-8(e).

### How is each encoder stage checked?

With `encodeBits` enabled, the [radio fixture](../../../../../tests/protocol/vdes/M20922VdesTransmissionBits.test)
records the protected input, the interleaved input to the second turbo
encoder, the bits entering the scrambler and the final output. The
[Python reference](../../../../../tests/protocol/vdes/vdes_bits.py)
reconstructs the stages from the protected bits and the Link ID.
It compares 124,801 output bits across 24 transmissions, including
the Table 3 codewords for ASM and terrestrial VDE. The published Link 5
fingerprint remains an independent check on the reference calculation.

**Reed–Muller Link ID.** The fixture passes IDs 0–63 to the
[transmitter’s Link ID writer](../../../../../src/ardora/physicallayer/wireless/vdes/VdesTransmissionBits.cc)
and checks that it rejects 64. For each valid input, the reference
computes the parity of each Table 2 column selected by the six ID bits,
starting with the most significant bit D0. It compares all 32 results
with the unmasked word (V2E-036). The exclusive OR of that word and the
serialized output must equal `c2e28e4f` in transmission order (V2E-037).
For ID 0 the unmasked word is zero, so the output is the mask itself.
ID 1 selects the last row, changing `04007fff` to `c6e2f1b0`. A separate
comparison checks each serialized result against Table 3 (V2E-038).

For Links 1–7, 11, 17 and 19 the fixture also compares bits 54 through
85 of the departure trace, counting from zero, with the serialized
word. The other IDs exercise the writer directly. This checks bit order
at the mapper input. Symbol placement, modulation and whether each
satellite burst format carries a Link ID remain separate questions.

**Information and check sequence.** The twelve selected turbo modes
take their data, any padding and the checksum most significant bit
first (V2E-056). Link 20 uses a 16-bit checksum. Annex 2 §1.2.5
cites ETSI Part 2 without a version. The independent register follows
[ETSI EN 301 545-2 V1.4.1 §7.3.4, Figure 7-10](https://www.etsi.org/deliver/etsi_en/301500_301599/30154502/01.04.01_60/en_30154502v010401p.pdf#page=145).
A seven-byte paging response padded with three `23` octets yields
`7131`. The ten-byte short uplink ending in `96` needs no fill and
yields `6bd4`. These hexadecimal values match the transmitted check
sequences on single information blocks (V2E-098).

**Uncoded terrestrial ASM.** For Links 1–3 two different inputs per
link end in ten zero termination bits after the CRC and before scrambling
(V3L-130, V3W-011). The checker starts the scrambler afresh for each
packet and compares every output bit. A repeat of the first Link 1
input immediately after its alternate also matches (V3L-069). These
checks stop before symbol mapping. They do not test an unused satellite
termination field.

**Interleaving.** Equal input bits can hide a swap. For example, swapping
two zeros in a padded message leaves the entire encoded packet unchanged.
The fixture therefore labels each input position with its binary index.
One synthetic block carries the low bit of each index, the next carries
the second bit, and so on. The 127 resulting traces distinguish every
position across all 12 coded modes. The checker uses the one-based
equations of §A2-1.2.4.3 to determine which input index belongs at each
output position (V2E-043, V2E-070 and V2E-071). The synthetic blocks
exercise the encoder directly and never enter the radio medium.

**Table 4 selection.** For each position mask the reference also compares
every bit before scrambling. These 127 inputs yield 1,605,589 bits across
Links 4–7, 11, 17 and 19–21 (V2E-065) and Links 25, 28 and 32 (V2E-066).
The comparison uses each row's factors, prime values and data and tail
patterns. Only primes reached by the permutation affect the result.
For example, Link 5 uses just the first prime, while Link 28 uses all
eight. Values congruent modulo `k2` produce the same permutation.
Unselected rows, including the suggested defaults for Links 8–10 and
the no-tail exception on Link 34, remain outside this check.

**Link 28 block boundaries.** The factorization 16 × 330 applies to
each of four 5,280-bit blocks. Two additional encoder inputs place
a single one at positions 5,279, 5,278, 5,277 and 5,276 in successive
blocks and then reverse the block order. Each block now has a different
predecessor. Its interleaved bits and 21,136 coded bits, including the
16-bit tail, must move with it. Scrambling continues across the entire
84,544-bit sequence. This detects observable carryover between blocks.
Correct termination returns the registers to zero, so the output cannot
show whether the implementation also resets them explicitly.

**Before puncturing.** Puncturing discards some parity bits, so a
correct transmitted sequence can hide a wrong branch output. For each
of the 12 coded modes the fixture replays the information bytes checked
at radio departure. The optional encoder trace records the active
branch, switch position, systematic bit, both parity bits and three
register bits after each clock. The replay must produce the same coded
sequence as the departure. The trace comes from this separate encoder
call and adds no radio transmissions.

The reference evaluates the common [ETSI EN 302 583 V1.2.1 §5.3.1](https://www.etsi.org/deliver/etsi_en/302500_302599/302583/01.02.01_60/en_302583v010201p.pdf#page=15)
transfer functions using previous inputs and parity outputs. The
transmitter instead computes parity from the register taps. Both
branches start at zero. One takes the original input and the other
takes the independently permuted input. Each exercises all eight prior
states with both input values in every selected mode (V2E-053 through
V2E-055 and V2E-057 through V2E-059, V2E-063). The comparison covers
the shared constituent code with VDES interleaving and rate adaptation.

Across 15 blocks the trace contains 37,928 paired data clocks and
90 single-branch termination clocks. During termination the first
branch takes three feedback clocks, followed by three on the second.
Link 5 enters termination in states `010` and `110`, newest delay
first. The first branch produces `101 111 000` and the second produces
`110 010 111`, with each triplet in systematic, parity 0, parity 1
order. Interchanging the branches would change the observed sequence.
Link 21 provides a satellite control with starting states `010` and
`111`. Both branches must end every block in state `000` (V2E-060
through V2E-062).

**Coding and termination.** For each transmitted block, the reference
clocks the two Figure 8 encoders and applies the Table 5 selection
pattern. A zero drops an output and a one retains it. The comparison
includes the transition between the printed lines of pattern 8 and
the incomplete last period on Link 4. During the six termination clocks,
Table 6 also permits repetition. Link 32 exercises two copies of a
systematic bit. Link 28 restarts the encoders for each of four 5,280-bit
blocks. The probe checks the complete result before scrambling
(V2E-044, V2E-072, V2E-073 and V2E-076 through V2E-078).

For rates 1/2, 2/3 and 3/4 (V2E-083), the reference applies the
six-clock procedure in [ETSI EN 302 583 V1.2.1 §5.3.2](https://www.etsi.org/deliver/etsi_en/302500_302599/302583/01.02.01_60/en_302583v010201p.pdf#page=16).
M.2092-2 supplies the VDES
patterns 6a, 7a, 8, 8a and 8b in Table 6. Each entry in these rows
either omits a bit or sends it once. The original Link 6 packet yields
identical tails for 8b and 6a. Setting each information bit to the
value of bit 5 of its zero-based index (mask 32) gives `0100111000`
for the required 8b and `0001111000` for 6a. The comparison can
distinguish those choices even though both tails contain ten bits.

**ASM forward error correction.** On each of Links 4–7 the fixture flips
bit 100 of the information block, counting from zero, after the MAC
computes the CRC. Recomputing the checksum would change additional bits.
The altered block therefore tests the transmitter with an invalid CRC.
The single change moves to interleaver position 793, 39, 275 or 713,
respectively. The reference checks both departures on each link through
interleaving, coding and scrambling (V3L-066 through V3L-068). The
termination bits change in every pair. Pattern 8a retains 11 termination
bits on Link 4 and pattern 8b retains ten on Links 5–7, giving coded
lengths of 1,280, 394, 906 and 1,418 bits before the header.

**Table 6 clock order.** Each selected pattern occupies one printed row.
The six clocks retain 2, 2, 1, 2, 2 and 1 bits for 8b on Link 5 and
4, 4, 3, 4, 4 and 2 bits for 2e on Link 32. Equal outputs can hide
a reversal. The fixture therefore sets a single bit in each of six
otherwise empty inputs per link, using positions 0–5 on Link 5 and
0–4 and 10 on Link 32. After comparing the retained bits with the
reference, the checker tries all 720 permutations of the six output
groups. Only the printed order matches all six probes for each pattern
(V2E-085 and V2E-086). These twelve direct encoder calls contribute
no radio departures. The separate branch traces cover discarded bits for
the reference inputs. Waveform behavior and receiver error correction
remain outside these checks.

**Scrambling.** A synthetic Link 28 input of all zeros yields an
all-zero coded sequence, so the 84,544 output bits reveal the Figure 9
sequence directly. Each actual packet must match a freshly initialized
reference, including uncoded ASM Links 1–3. Link 28 keeps the scrambler
running across its four blocks (V2E-045, V2E-107 and V2E-108).

The comparisons stop at the input to symbol mapping. Satellite VDE
output excludes training, Link ID fields, pilots, stuffing and spreading.
No modulation or receiver decoding performance follows from these checks.

### Which termination patterns can be tested without a radio?

The [direct fixture](../../../../../tests/protocol/vdes/M20922VdesTailPatterns.test)
checks all 22 rows of M.2092-2 Table 6 (printed p. 19, PDF p. 21).
The 12 configured coded modes select eight of these rows. The fixture
supplies the six triplets of systematic and parity bits directly to the
[same function](../../../../../src/ardora/physicallayer/wireless/vdes/VdesTransmissionBits.cc)
that writes the tail in a transmission. This isolates the copy rules
from the choice of radio mode and the register states that generated
the triplets.

For each pattern, 18 inputs set one bit at a time. The position and
length of the resulting run of ones identify where that bit was copied
and how many times. An omitted bit produces all zeros. All-zero and
all-one controls bring the total to 440 vectors and 6,520 output bits.
The reference reads the six columns of each clock in the printed order,
using the active branch for that clock (V2E-079, V2E-085 and V2E-086).
The test also checks that appending a tail preserves the bits already
written and that an unknown pattern raises an error.

| Tail ID | Systematic copies at clocks 1–6 | Total bits | Decision |
|---|---|---:|---|
| 0 | 3, 3, 3, 3, 3, 3 | 30 | V2E-080 |
| 1 | 3, 3, 2, 2, 2, 3 | 27 | V2E-081 |
| 2 | 2, 2, 2, 2, 2, 2 | 24 | V2E-082 |

Each of these three rows also passes both parity bits once per clock.
The five lettered variants of ID 2 produce 18, 16, 12, 8 and 21 bits
respectively. Some different IDs have identical rows, so agreement
alone cannot identify which ID a transmitter selected. These inputs
exercise the copy operation directly. They do not establish that a
radio mode uses the pattern. The following comparison tests the choice
to omit a tail.

### Incomplete puncturing periods

Link 4 ends four clocks into a six-clock period. M.2092-2 Annex 2
§1.2.4.5 (PDF pp. 21–22) counts the bits retained at those clocks.
Table 4 assigns 952 information bits and pattern 8. The six columns of
Table 5 retain 2, 1, 1, 1, 1 and 2 bits in order. The first 158 periods
therefore supply 1,264 bits and the last four clocks supply five more.
Table 6 pattern 8a appends 11 termination bits, bringing the total to
1,280. Link 5 provides a complete-period control with 288 input bits,
384 retained bits and ten termination bits.

The [departure fixture](../../../../../tests/protocol/vdes/M20922VdesTransmissionBits.test)
and [independent reference](../../../../../tests/protocol/vdes/vdes_bits.py)
compare the entire sequence for both links before and after changing
information bit 100. An extra full period would put the Link 4 tail three
bits late. Checking only the length could miss a substitution at the same
position. The [paired replay](../../../audit/campaign/qualification-vdes-period.csv)
of runs 0 and 1 checks the coded output with bit modeling enabled and
preserves the packet and airtime controls with it disabled. V2E-089,
V2E-090 and V2E-091 cover this transmitter profile. Receiver handling of
incomplete periods (V2E-088) remains separate.

### Why does Link 34 end with data?

Table 4 note (2) specifies that Link 34 emits no tail bits (V2E-068).
The encoder still clocks each constituent encoder three times in feedback
mode to return it to zero. The [boundary fixture](../../../../../tests/protocol/vdes/M20922VdesTailBoundary.test)
checks both final states for each block and compares the entire serialized
output with an [independent calculation](../../../../../tests/protocol/vdes/vdes_bits.py)
that stops after the last data clock on Link 34.

Links 33 and 34 use Table 5 pattern 4, which selects X, Y0 and Y′0
from the six outputs at every information clock (V2E-075). Each clock
completes one pattern period, so a block of K information bits produces
3K coded data bits before termination (V2E-087). Link 33 then adds
3, 3, 2, 3, 3 and 1 bits from the six clocks of Table 6 pattern 4a.

| Link | Information bits | Coded data bits | Tail bits | Net symbols from Table 11 |
|---|---:|---:|---:|---:|
| 33 | 4,280 | 12,840 | 15 | 12,855 BPSK |
| 34 | 2 × 4,160 | 2 × 12,480 | 0 | 2 × 6,240 π/4-QPSK |

The reference applies each Table 4 permutation separately (V2E-066).
Flipping input bit 4,159 or 4,160, numbered from zero, changes only the
corresponding Link 34 block. The second block starts at coded bit
12,480, and bit 24,959 completes the final two-bit symbol. On Link 33
the two variants flip the last and first input bits. Both links reject
inputs one bit short or long.

Tables 4–6 and 11 appear on PDF pages 19–21 and 27–28 of M.2092-2.
The symbol counts follow from the modulation order. Neither link is a
configured radio mode, so this check covers no packet framing, pilot or
synchronization placement, modulation or whole-burst timing.

### Where does the CRC go when one message contains three segments?

**One Link 17 packet carries one CRC after the last segment and any
padding** (V2E-092, V4W-062 and V4W-063). The [short-message fixture](../../../../../tests/protocol/vdes/M20922VdeTerSegmentCrc.test)
uses the lower layout of M.2092-2 Figure 43. It packs Table 54 unsigned
segments with transaction ID `1234` (hexadecimal) into one unacknowledged
Message 93. The source sends the payload through the terrestrial socket.
At radio departure the fixture compares every packet byte and all 1,872
bits presented to the encoder. The Link ID prefix is outside the check.

In run 1 the 12-byte Table 41 header and three segments of 7, 11 and
200 bytes fill all 230 bytes before the CRC. Each segment includes its
four-byte header. Runs 2–4 invert the high bit of the first payload
byte in just one segment. In run 5 the last segment loses one byte,
so the message length drops to 229 and a separate Message 81 occupies
the remaining byte.

| Run | Change | CRC-32 in transmission order |
|---|---|---|
| 0 | One full-length segment | `2cb8470f` |
| 1 | Three segments | `9cf494ae` |
| 2 | Change first segment | `f379add3` |
| 3 | Change middle segment | `d719e2c1` |
| 4 | Change last segment | `f2dd7b48` |
| 5 | One padding byte | `edce7a6d` |

Independent polynomial division gives the listed remainders. Restarting
at the final segment in run 1 would give `5b2b3850`. The frame decoder
rejects that trailer and the unchanged run 1 trailer on each altered
payload. The receiving socket delivers exactly one payload, which the
fixture walks using the declared segment lengths. The socket itself
does not split the segments (V4A-186). The comparison covers one
packet. Allocated transfers that split one segment across several
bursts exercise a different boundary.

### Which CRC-32 procedure does ARDORA verify?

**V2E-097 is verified for the M.2092-2 and H.222.0 procedure.**
In run 1 of the [departure fixture](../../../../../tests/protocol/vdes/M20922VdesTransmissionBits.test),
the probe compares the entire Link 5 information block at the encoder
input, including the four bytes appended to the acknowledgment.

The 256 protected bits in §A3-8(b) produce the published `5af2947c`
trailer in step (c). The transmitter matches that example and the
[H.222.0 Annex A](https://www.itu.int/rec/dologin_pub.asp?id=T-REC-H.222.0-202308-S%21%21PDF-E&lang=e&type=items#page=262)
procedure with an all-ones initial register, polynomial `04c11db7`
and an uncomplemented remainder. Processing the complete block leaves zero.

The other citation in §A2-1.2.5 points to [V.42 Annex A (1996)](https://www.itu.int/rec/dologin_pub.asp?id=T-REC-V.42-199610-S%21%21PDF-E&lang=e&type=items#page=55),
whose checks are 16 bits. The [2002 edition](https://www.itu.int/ITU-T/recommendations/rec.aspx?rec=5692)
removed that annex. Its [32-bit procedure](https://www.itu.int/rec/dologin_pub.asp?id=T-REC-V.42-200203-I%21%21PDF-E&lang=e&type=items#page=25)
uses the same polynomial and initial state but processes protected
octets least significant bit first and complements the result. For the
same bytes this yields `741f561b` in reflected notation, or `1b561f74`
in frame order. An M.2092-2 receiver processing that alternative trailer
would obtain `8178423f` instead of zero.

[Source question V2E-112](../../../audit/campaign/source-questions.csv)
keeps the original V.42 citation open. Resolving it requires clarification
of the intended edition, clause and scope of equivalence. The V2E-097
verdict makes no claim of equivalence to V.42 framing.

## Which signed bulletins change mobile access?

A ship that rejects a signature must behave as though the message never
arrived (M.2092-2 §A4-4.15, PDF p. 93, V4A-035). In the
[reception fixture](../../../../../tests/protocol/vdes/M20922VdeTerTbbReception.test)
version 1 permits transmission. A higher-priority version 2 would
disable it. At 64 s the application submits six bytes. A valid update
prevents the burst, while a failed check leaves the original simplex
map active and the request succeeds with one Message 93 on the lower band.

| Runs | Update | Receiver observation |
|---|---|---|
| 6–8 | No pin, with no update, an unsigned update or an untrusted claim | Only the unsigned update changes the active board. |
| 9–12 | Pinned simplex, with a valid signature, a changed signature bit, no signature or a changed version | Only run 9 disables transmission. |
| 13–15 | Sharing simplex, with a valid signature, a changed signature bit or a changed lifetime | Only run 13 selects the sharing map. |
| 16–18 | Duplex, with a valid signature, a changed signature bit or a changed upper-channel short-data limit | Only run 16 selects the duplex map. |
| 19–20 | Same pin as runs 13–18, with no update or a changed certificate fingerprint | Both retain version 1 and transmit once. |

For V4A-036 the fixed vectors use ECDSA on P-256 with SHA-256. The
second certificate covers signed inputs of 60, 63 and 88 bytes for
simplex, sharing simplex and duplex. The [wrong-curve control](../../../../../tests/protocol/vdes/M20922VdeTerTbbWrongCurve.test)
supplies a valid secp256k1 certificate with the same key size. The ship
rejects the configuration before reception with the specific P-256 error.
Together these tests cover the [pinned terrestrial verifier](../../protocol/vdes/standards.md#terrestrial-bulletin-authentication).
The model does not sign outgoing boards or validate a certificate chain.

## Terrestrial access and session checks

The seven fixtures below passed 102 runs in each of the debug and release
builds. They test how a ship selects a slot, how an assigned exchange
survives a rate change and when another transfer can use the same lane.

### Which slots remain available?

An unused data channel can supply extra random access channel (RAC) slots
during the current frame. The transmitter still applies the selection
rules in Annex 4 §§4.21.1 and 4.25. For example, the two groups of six slots
advertised in [ReusePool](../../../../../tests/protocol/vdes/M20922VdeTerReusePool.test)
span slots 383 through 394. Only 384 and 390 are ordinary RAC positions.
The other ten belong to unassigned data channels. This short interval is
a test configuration that makes every rank observable (V4A-133).

| Runs | Nearby AIS reservation | ASM occupancy in 383 and 384 | Candidate order observed on air |
|---|---|---|---|
| 0–11 | None | Neither channel | 383–394 |
| 12–20 | 387–389 | Neither channel | 383–386, 390–394 |
| 21–29 | 387–389 | One channel | 385–386, 390–394, then 383–384 |
| 30–38 | 387–389 | Both channels | 385–386, 390–394, then 383–384 |
| 39–46 | 387–388 | One channel | 385–386, 389–394 |

With seven free positions the ship adds both occupied positions from the
next applicable tier. Shortening the AIS reservation by one slot restores
eight free positions, so neither occupied slot enters the draw. Each run
forces one rank and checks the transmission time and shore delivery. The
ordering within a tier describes the model. The standard sets the order
in which tiers are considered.

[ReceiveWindows](../../../../../tests/protocol/vdes/M20922VdeTerReceiveWindows.test)
compares four pairs of runs for V4A-106 under Annex 3 §4.3.6. Each pair
holds the random rank fixed while changing a receive commitment.

| Runs | Change at the ship | Measured effect on access |
|---|---|---|
| 0–1 | Protect the terrestrial bulletin and its arrival margin | The pool falls from 15 to 12. The first departure moves from 361 to 362. |
| 2–3 | Enable reception of the default satellite bulletin | Searches starting at 2300 and 2324 yield no draw. The ship transmits at 2348 after the reserved interval ends. |
| 4–5 | Request an acknowledgment from the other vessel | The pending reply prevents a draw at 385. The peer replies within its window and the queued shore message leaves at 397. |
| 6–7 | Assign a shore transmission to the ship on logical channel 5 | Removing 380 and 386 from the 12 positions starting at 378 moves rank two from 380 to 381. The ship receives the 2,200-byte downlink and acknowledges it. |

The bulletin comparisons test scheduled protection. They do not require a
satellite transmitter or demonstrate successful satellite bulletin decoding.

### What changes at a coverage boundary?

In [LiveHandoff](../../../../../tests/protocol/vdes/M20922VdeTerLiveHandoff.test)
the western station renews a live simplex uplink on lane 1 for frame 35.
Its bulletin remains valid as the vessel enters the eastern duplex area
(V4A-021, §A4-4.14). The old request ends with an interruption and the
ship stops using the renewed lane. The eastern grant and both data bursts
use the upper band with lane 3 assigned to data. The ship's first return
transmission uses the lower band at offset 87, and all 300 bytes arrive
intact. This exercises the modeled band pair and two advertised maps.

### Which signaling slots advance a session?

[SignalingSlots](../../../../../tests/protocol/vdes/M20922VdeTerSignalingSlots.test)
compares Messages 92 and 93 in a signaling slot and one slot later on
simplex, duplex and autonomous maps. With free data reuse disabled,
both copies decode but only the in-slot copy reaches the application.
Only a valid Message 92 elicits Message 13. The [allocation test](../../../../../tests/protocol/vdes/M20922VdeTerAllocationSlots.test)
adds 16 runs for V4A-025, four each on controlled simplex, duplex,
autonomous and sharing simplex maps. Each group starts with a successful
100-byte transfer. Delaying each request (90) by one slot prevents the
grant. Delaying each grant (4) prevents the first data burst. Moving the
acknowledgment (13) to the next lane's data signaling channel allows the
data burst but prevents success by 35 s. The receiving decoder sees
each shifted message intact. These controls exclude optional reuse of
free data slots for random access.

### Which response changes the session?

For V4A-125, [DschReception](../../../../../tests/protocol/vdes/M20922VdeTerDschReception.test)
suppresses the first shore response and transmits a replacement. The ship
decodes each response, but only the assigned data signaling channel (DSCH)
at frame offset 86 changes the session under §4.23. A final acknowledgment
completes it, a renewal permits another fragment and termination code 3
ends it immediately. Identical responses at offsets 83, 84, 85, 87 and 91 leave
the sender waiting until the acknowledgment history expires. The last
offset is in the next frame.

A change in Link ID can increase the payload capacity without changing
frequency (§4.7, V4W-066). [DuplexTransition](../../../../../tests/protocol/vdes/M20922VdeTerDuplexTransition.test)
measures the 100 kHz bands on both sides of the transition from Link ID
17 to 19. In duplex operation the ship sends data and downlink feedback
at 157.2375 MHz, while the shore sends data and uplink feedback at
161.8375 MHz. The simplex controls use 157.2375 MHz in both directions.
The receiver checks every delivered byte. This comparison covers the
upward transition on the configured bands.

### When can a second transfer use the lane?

[LaneLifetime](../../../../../tests/protocol/vdes/M20922VdeTerLaneLifetime.test)
restricts the shore to one data and signaling pair, logical channels 5
and 6 (V4A-149, §4.28.4). A second downlink queues before or after the
incumbent completes. In the failure pair the receiver discards fragment
one on its first transmission and all three retries. The incomplete
segment never reaches the application.

In both outcomes the second vessel receives the first grant that can
activate after the model's three subsequent frames of acknowledgment
history. The grant arrives at offset 54 of the frame preceding activation.
This distinguishes retaining the lane through the original exchange from
the additional hold used by this profile. The clause does not prescribe
that extra delay.

## Terrestrial retry exhaustion

Run 3 of [M20922VdeTerFragmentLoss](../../../../../tests/protocol/vdes/M20922VdeTerFragmentLoss.test)
checks the general retry rule in Annex 4 §4.27 (V4A-137). The ship sends
8,000 bytes on a controlled simplex uplink. Interference destroys fragment
zero on its first transmission and all three retries. The shore station
ends the exchange with adaptation code 3, the ship reports failure and
the receiving application gets no incomplete segment.

The first negative acknowledgment and its accompanying grant originally
caused a retry. One frame after termination, a scripted radio transmits
those same bytes in the same data signalling channel (DSCH) position.
The probe sees the replay once at the ship's MAC input, so silence on the
uplink cannot be explained by losing the replay. No new request or data
appears until the application submits a different 700-byte segment at
100 s. One fresh request then leads to four fragments numbered 0 through
3. The probe checks their bytes and confirms that only this segment
arrives, exactly once.

This establishes the observable effect of session removal for the tested
uplink. The replay precedes fresh access, so the result does not cover
feedback arriving inside another transfer's reply window or the special
retry rules of other access schemes.

## Candidate selection and busy control

Five fixtures passed in release and debug. The [coverage table](coverage.md)
lists their run selections. The comparisons below follow a reservation
or a control message from reception to the actual transmission decision.

### Which receivers influence a transmission?

In `M20922AsmEquipmentCandidates`, a ship would normally send an ASM1
broadcast in slot 2500. A decoded AIS timeout-zero reservation or an
ASM2 reservation excludes that slot. Terrestrial VDE activity instead
lowers its priority, and enough free alternatives exist to skip it.
In all three cases the ship sends in 2501. The paired controls disconnect
the AIS input from the coordinator, disable ASM2 or stop the terrestrial
MAC while leaving its receiver in place. Each restores slot 2500.
The fixture compares the input bits, transmission and reception times,
band and received power within each pair (V3A-013 and V3A-014,
A3-4.5.3, p. 43).

`M20922VdeTerCandidateInputs` asks the same question for the terrestrial
random access channel (RAC). The test always selects the first eligible
slot. An AIS booking, an ASM burst or a lower-band VDE burst shifts the
departure from 384 to 390. Detaching the AIS or ASM input restores 384,
even though the corresponding MAC still observes the activity. The
upper-band VDE case illustrates why the active channel plan matters.
The same upper-band burst leaves slot 384 usable while the receiver sleeps
in simplex operation. In duplex operation the receiver hears the burst
and the ship waits until 390 (V4A-103 and V4A-104, A4-4.21.1, pp. 97–98).

### What happens when the first choice changes?

`M20922VdeTerRacFallback` forces every selection index in pools that
reach eight candidates under rule 4 or rule 5. The longer interval adds
two free slots, so selection stops at rule 4 even though some rule-5
slots occur earlier. When only seven remain after rule 5, the ship makes
no draw in the first interval. It transmits at slot 486 after a new
search. A late AIS transmission from the same ship also displaces a
chosen candidate under each of the five rules (V4A-080 and V4A-108,
A4-4.19.1 and A4-4.21.1, pp. 95–98).

A separate test, `M20922VdeTerAisProtection`, measures the consequence
for the receiving ship. A nearby peer sends the same AIS position report
in slot 378 in every run. The local VDE application, when enabled,
submits its request at slot 330. Success means the reporting module receives
the peer’s identity and coordinates before slot 379.

| AIS reservation | Local VDE departure | Position received |
|---|---|---|
| Slot 378, learned at 350 | No request | Yes |
| Slot 378, learned at 300 | 384 | Yes |
| Slot 378, learned at 350 | 558 after a second search at 510 | Yes |
| Slot 384, learned at 350 | 378 | No |
| Slot 384, learned at 350 | No request | Yes |

The last two runs isolate a missed report when the reservation points
to the wrong slot and the ship transmits during reception. With correct
notice, even a booking learned after selection protects the report.
V4A-076 is verified for this single encounter. The runs establish no
general loss threshold for collision avoidance. V4A-106 remains partial
because the tests still need to isolate reception commitments for
addressed messages, VDE data and bulletins (A3-4.3.6, pp. 40–41).

### Does the satellite busy control stop pending traffic?

`M20922VdeSatBusyTraffic` compares six rounds of pair-A traffic with
the same rounds under a busy indication in the middle two. The first
affected round already has work pending when the ship receives priority
255. The next round submits new requests while the indication is active.
In the open control each round produces a resource request, two short
uplinks and a short-downlink acknowledgment (Types 20, 23, 33 and 36).
The ship receives the scripted downlink in both busy rounds but emits
no satellite burst between receipt of 255 and receipt of the reopening
control. All six affected application requests return `VDE_NO_ACCESS`.
Both subsequent rounds complete normally.

This verifies V5W-044 for the exercised random access traffic (A5-3.10.2,
Table 72 field 6, p. 138 and Figure 52, p. 129). Type 29 feedback on an
already assigned channel remains outside the comparison.

## ASM access and load

Four new fixtures and the extended [access probability sweep](../../../../../tests/protocol/vdes/M20922AsmAccessProbability.test)
verify five mandatory decisions in debug and release. The [coverage table](coverage.md)
lists the run selections. The tests distinguish the time a station spends
listening to other transmitters from the allowance it consumes when it sends.

### Which slots can a station use?

A designated ASM opportunity can conflict with reception even when the
two services use different frequencies. In `M20922AsmBulletinProtection`,
the satellite begins its bulletin 2 ms before the UTC minute. A one-slot
ASM1 burst starting in slot 2248 finishes in time, while the same burst
starting in 2249 would overlap the bulletin. The ship defers the latter
to its next designated slot, 110. Without either bulletin service, it
can use slot 0. With terrestrial reception, satellite reception or both
enabled, the ship skips slot 0, adopts the enabled bulletins and sends
in slot 110. This comparison uses satellite pair A and the terrestrial
lower leg (V3A-025, A3-4.5.3, A4-4.8.1 and A5-3.5.1, pp. 43, 75 and 126).

A reservation also depends on who announced it. In `M20922AsmBaseIdentity`,
two shore stations at 200 m send AIS Message 4 in slots 100 and 350.
Swapping their order leaves the ASM Message 7 bytes, transmit power and
slot 300 unchanged. At slot 325 the mobile excludes slots 400 and 401
only if the first AIS report identifies the shore station that sent
Message 7. After both reports arrive the exclusion applies in either
order. The probe observes reservation state at a fixed distance
(V3W-140, A3-7.10 footnote 8 and Table 33, pp. 63–64).

### Channel occupancy and the transmission allowance

Under A3-5.3 (p. 51), a receiver counts detected slots separately on each
channel. `M20922AsmLoadPercentage` sends a one-slot opening block in slot
30 and a three-slot continuation in slots 50–52. The receiver decodes
both blocks. As the continuation arrives, the measured count rises from
one to four in steps of one. At slot 2280 the first slot has left the
2,250-slot window. The count then falls from three to zero over slots
2300–2302. Each of 13 samples compares the percentage with the expected
slot count divided by 2,250 and multiplied by 100. The other channel
remains at zero, and the second run exchanges their roles (V3T-018).

The mobile transmitter has a separate limit of 50 ordinary slots per
channel in a rolling minute (V3T-019). In `M20922AsmChannelAllowance`,
48 occupied slots leave room for both slots of Message 6. The next
broadcast waits until slot 4500. With 49 occupied slots, Message 6 can
start at 4499 because its second slot coincides with the oldest slot
leaving the window. The test reaches the limit on each channel separately.
With both enabled, one station completes 110 requests and reaches 58
slots in a single minute, 29 on each channel. This rules out a shared
50-slot cap in this run. Simultaneous saturation of both channels was
not exercised.

## Timing and signaling

Five fixtures extend the [coverage table](coverage.md) with six mandatory
decisions. Each passed in release and debug. The times below describe
transmissions observed at the simulated radios.

### A shared minute boundary

In `M20922VdeTerBulletinUtc`, the station starts 41 or 53 seconds into
a UTC minute, so the next minute begins at simulation time 19 or 7 seconds.
The test observes two successive minute boundaries in each run. When the
terrestrial bulletin starts in slot 0, AIS Message 4 follows in slot 15,
400 ms later. Reversing the order puts AIS in slot 0 and the bulletin
in slot 12. The probe checks the actual start times and counts departures
one simulation tick before and after each expected start. This verifies
alignment to direct UTC on a shared station for V2E-013 (A2-1.2.2, p. 12).
It does not exercise drifting clocks or loss of the time source.

The bulletin board signaling channel (BBSC) has three opportunities per
90-slot frame. A four-fragment bulletin beginning at position 0 uses slots
0, 6, 12 and 90. Beginning at position 2 moves them to 12, 90, 96 and 102.
On both 157.2 and 161.8 MHz, every burst carries Link ID 11 and 54 information
bytes on a 25 kHz channel. Its modeled duration of 496 symbols at 19,200
symbols per second fits within a slot. The receiving vessel also selects
the shore bulletin (V4W-074, A4-4.8.1 and Table 8, pp. 75 and 24–25).

### Which station sent the message?

`M20922AsmSourceIdentity` reads the 32-bit source identifier directly from
the transmitted bytes for ASM Messages 0 through 7. Both addressed paths
reverse the station identities in the Message 5 reply. In the relay case,
the outer ASM source is the repeater, 244001001, while the encapsulated
AIS Message 6 retains sender 503987654 and recipient 367123456. This
distinction lets the receiver identify the transmitting radio without
losing the original endpoints (V3A-085, A3-4.5.8.2 and Tables 26–33,
pp. 49 and 58–67, with M.1371-6 Table 52, pp. 117–118).

### Short-data limits and acknowledgment roles

Outside shore coverage, `M20922VdeTerShortQuota` forces the last eligible
choice in a 235-slot selection interval beginning at 234. The first request
uses slot 468. Moving the search one slot earlier excludes 468, leaving
438 as the final choice. With two identical requests, the second waits
until 558 because the first consumed the frame quota. A fresh quota lets
a request use 480 in that same frame. The one-burst default is an ARDORA
profile choice. A4-4.20 requires the default limits to apply, and Table 47
expresses the quota in bursts per frame (V4A-092, pp. 97 and 86).

For acknowledged short data, Table 38 names the random access channel
(RAC) generically. ARDORA follows the more specific station roles in
Table 40, as recorded in V4W-133. In `M20922VdeTerShortAckRoles`, the
same 13 bytes travel in both directions without a resource allocation.
The ship sends Message 92 in RAC slot 378 and shore acknowledges in
announcement signaling channel (ASC) slot 420. In reverse, shore sends
in ASC slot 240 and the ship acknowledges in RAC slot 468. Both senders
complete successfully. The V4W-118 verdict depends on this interpretation
of Tables 38 and 40 (pp. 80 and 82).

### When the announcement slots fill up

A4-4.22 (p. 98) permits shore to use RAC during high congestion. ARDORA
keeps using ASC. In `M20922VdeTerAscCapacity`, each Message 92 has a
different recipient so waiting for an acknowledgment from one vessel
cannot block the next request. Six requests fill slots 234, 240, 246,
252, 258 and 264. A seventh waits through the intervening RAC opportunities
until ASC slot 324. All seven payloads arrive. The observation ends before
all acknowledgments are due. Together with the shore Messages 4 and 90 in
`M20922VdeTerCoveragePaths`, these runs cover V4A-117 in the ASC-only
profile. The optional switch to RAC remains outside this profile.

## Access and coverage comparisons

The four fixtures below passed in debug and release. Their [run selections](coverage.md)
cover ten mandatory decisions and one open question about how the ship
reports a lost satellite fragment.

### When does a reservation block access?

A two-slot ASM burst needs both slots to be free on the selected channel
(A3-4.5.3, p. 43, V3A-016). In `M20922AsmSpanConflict`, a peer advertises
a two-slot reservation beginning at slot 2402. The vessel can therefore
start Message 6 at 2400. Moving that reservation one slot earlier leaves
2400 free but blocks 2401, so the first complete opportunity starts at
2403. The same shift occurs on ASM1 and ASM2, each enabled separately.
The peer sends only the advertisement, isolating the effect of the booking
from interference during transmission.

For short terrestrial messages, `M20922VdeTerShortRanks` forces every
possible selection index after the ship learns an AIS reservation for
slot 306. The 18-hexslot interval begins at 289 and ends just before 397.
Each hexslot contains six slots, but only eight random access channel
(RAC) positions remain eligible after excluding 306. The test checks the
draw range and the transmission at each of 294, 300, 312, 318, 378, 384,
390 and 396 for ship-to-shore Message 93. For ship-to-ship Message 92,
a controller override extends the interval to 20 hexslots, adding 402
and 408. The final candidate is exactly one slot before the new end.
This verifies how a draw selects an eligible slot under the two maps
(A4-4.20–21 and A4-4.28.9–10, pp. 97–98 and 105–106, V4A-170 and
V4A-175). The forced draws do not measure random number quality.

### Who allocates the channel?

`M20922VdeTerCoveragePaths` sends the same 500 bytes in four cases.
Before submission and on air, the test checks which shore bulletin
the originating ship uses. It reads the request and allocation fields
from the transmitted bytes, then checks the granted frame, lane and Link
ID against the data bursts and compares every delivered byte.

| Destination | Outside shore coverage | Inside controlled simplex coverage |
|---|---|---|
| Broadcast | The ship combines Messages 90 and 4 in one RAC burst. | The ship sends Message 90 on RAC and shore replies with Message 4 on the announcement signaling channel (ASC). |
| Second ship | The recipient returns Message 4 on RAC after the sender’s Message 90. | Shore grants the first hop on ASC, then announces and allocates the second hop on ASC. |

The probe compares each complete control burst with its permitted slot.
In the controlled frame, RAC occupies every sixth slot from offset 18
through 48 and ASC from 54 through 84. On the autonomous upper leg the
two functions alternate from offset 18. Data must use the assigned lane
in the following frame, although a transmitter may skip unavailable
positions. These cases cover V4A-040, V4A-043, V4A-142, V4A-145, V4A-155
and V4W-125 (Table 39, A4-4.16 and Figures 33, 34, 37 and 38, pp. 81,
93 and 99–104). Together with the mobile Message 92 sweep they cover
all three mobile message types in A4-4.22 (p. 98, V4A-118).

### Does the last loss report request another retry?

In `M20922VdeSatRetryLimit`, the ship receives the first fragment and
misses the second on every attempt. For each advertised limit N from
zero to four, the satellite sends exactly N byte-identical retries and
reports failure at the next grant’s first data opportunity. The ship
delivers no partial segment.

The distinction between current and historical reports matters here.
For N = 2, the ship reports the original loss and both failed retries
in three current masks. Five further reports repeat those losses in the
two history masks through the last observed grant. Across the sweep,
the corresponding counts are N + 1 and 2N + 1, counting only occupied
positions. Type 29 has no separate field for requesting another attempt.
A5-3.11 requires both accurate loss reporting and a limit on requests
(p. 149, Tables 72 and 80 on pp. 138 and 143–144). The [independent satellite](../../../../../tests/protocol/vdes/M20922VdeSatRetryIndependent.test)
continues granting the same session for two more subframes. For N = 1
and 2 the ship reports a failed final retry as lost, repeats its history
and acknowledges the following end fragment. Only a successful final
retry delivers the original 1,200 bytes.

At N = 0 the live satellite sends no retry. The ship still reports the
loss once in the current mask and once in history. In the independent
peer runs 4–5, the ship reports the failed or successful original
transmission and delivers the segment only in the successful case.
This zero-budget case exposes the ambiguity. Counting even the first
loss bit as a request would exceed the limit before any retry, while
clearing it would report a reception that never occurred. Table 80
fields 5–7 identify the three subframes and burst positions without
indicating whether the sender should act on a reported loss.

The model treats a mask bit as reception status. A loss can cause a
retry only while the satellite has budget for that fragment. This
interpretation preserves the required status even after exhaustion.
V5S-004 remains partial because these wire observations cannot establish
a separate ship-side request limit.

## Assignment and reuse

Five fixtures passed in release and debug, covering seven mandatory decisions.
They change the resource available to a station and follow the resulting
transmission through delivery. The [coverage table](coverage.md) links each
fixture to its run selections.

**Terrestrial reuse and timeout.** Under A4-4.25 (pp. 98–99), the second
vessel must wait even after the first vessel stops using the only simplex
lane. In `M20922VdeTerLaneReuse`, the observer holds the assignment for
three frames. During the first free frame the second vessel requests and
receives a grant for the same channels. The test checks that permission is
still absent one simulation tick before the next frame and becomes active
exactly at its boundary. Both transfers arrive intact (V4A-131).

For A4-4.27 (p. 99), `M20922VdeTerRetryTimeout` disables the use of spare
data lanes for random access, leaving the announced opportunities as the
only candidates. Starting at slot 188, four unsuccessful searches of 36
or 42 slots produce a no-access result at slot 332 or 356 respectively.
An authorized control at slot 414 extends the interval to 240 slots.
A fresh request at slot 420 then succeeds, distinguishing recovery from
a late transmission of the expired request (V4A-138).

**Satellite assignments.** In `M20922VdeSatGrantModes`, moving a terrestrial
reservation reverses the order in which the same receiver gets Link IDs
25 and 28 for two 900-byte downlinks (A5-3.5.5, p. 126, V5A-048). Both
first bursts start 120 slots after the corresponding announcement. With
four extra header bytes, ID 25 needs two 50 kHz bursts carrying 578 and
326 bytes, while ID 28 carries all 904 bytes in one 100 kHz burst. The test
compares the grant, timing, airtime and received bytes across successive
sessions. A mode change within one session and waveform performance remain
outside this comparison.

In `M20922VdeSatChannelChange`, a replacement satellite bulletin changes
the logical channel on pair A (A6-4, p. 158 and Table 67, V6-028 and
V6-029). Downlink channel 3 moves to 4, shifting the first data slot
from 120 to 210 within the subframe. In the uplink run, channel 7 moves
to 6 and the slot shifts from 480 to 390. Each receiver gets the replacement
map and the expected payload. The carriers stay at 161.9125 MHz downlink
and 157.3125 MHz uplink, so these runs establish time assignment changes
on a fixed frequency pair.

**Service area priority.** In `M20922VdesServiceBoundary`, a vessel receives
both assignments before moving to 10 m inside the eastern boundary, exactly
on it or 10 m outside (A6-4, p. 159, V6-032 and V6-033). Inside and on the
boundary, the first pair-C uplink burst waits until slot 4264. Outside,
it starts at 4260 and a later burst overlaps the terrestrial transmission
in slot 4262. Both payloads arrive in all three cases. Inside the area,
independently moving the shore lane and advancing the satellite window by
15 slots preserves separation in all four combinations. These observations
cover priority under one shore controller. They do not measure handover
between controllers or establish whether overlap would cause harmful
interference in a physical receiver.

## Access and recovery

The third follow-up verified six additional mandatory decisions within
the profiles below. Of the 130 VDES decisions still open, 63 have partial
evidence and 67 depend on a profile choice. The eleven fixtures ran a combined
579 simulations per build in release and debug with OMNeT++ 6.5.0 and INET 4.8.0.
The [ledger](../../../audit/campaign/observations.csv) records the exact
selections. Page references below use physical PDF pages of ITU-R M.2092-2.

### How the transmission probability changes

An ASM transmitter draws a value at each candidate slot. When the draw
exceeds the current transmission probability, the transmitter declines
the slot and increases the threshold for the next draw. With eight
candidates, the starting threshold is 12.5%. Figure 17 (p. 46) uses the
candidate count before decrementing it, so the first increase is
(100 − 12.5) / 8 = 10.9375 percentage points. The next threshold is
23.4375%. Decrementing first would give 25%.

The [ASM probability sweep](../../../../../tests/protocol/vdes/M20922AsmAccessProbability.test)
places draws 0.0001 percentage points to either side of the calculated
threshold. Runs 0–455 cover every initial candidate count from 8 to 235.
Runs 456–479 repeat the comparison after one, two and three declines
with 8, 12, 101 and 235 candidates. The fixture controls the candidate
set and draws, then checks the draw times, transmitted frame and result.

V3A-060 and V3A-067 are verified for the fractional formulas. Table 19
(p. 47) gives a maximum starting value of 12 even though 100 / 8 is 12.5.
Its minimum increment of 1 also exceeds the formula's first increment
with 235 candidates. V3A-061 retains the interpretation question. For V3A-050,
the probe reads the remaining candidate count and the attempt count
before each draw. With eight candidates and three successive declines,
it observes (8, 0), (7, 1), (6, 2) and (5, 3). No other station removes
candidates between draws, so each transition isolates one decline
(A3-4.5.7.4, p. 45).

### When the shore renews a lane

The [terrestrial renewal test](../../../../../tests/protocol/vdes/M20922VdeTerRenewals.test)
sends 43 fragments in one controlled simplex session. The first three
frames each carry 14 fragments. The shore uses the assigned data
signalling channel (DSCH) to acknowledge each frame and grant the same
lane for the next frame. After the last fragment, the fourth DSCH
carries an acknowledgment alone. The fixture checks the reassembled
payload and observes at least three more frames without a further grant
or data burst. This verifies V4A-128 under A4-4.24 (p. 98). Reuse by a
different client is a separate question under V4A-131.

### Satellite access before and after the draw

In the [priority test](../../../../../tests/protocol/vdes/M20922VdeSatAisConflict.test)
a ship normally requests a grant at slot 2880 and sends its three
fragments at slots 3540, 3541 and 3542. A scripted AIS report transmitted
by the same vessel at slot 2880 moves the request to slot 2885. Injecting
the report at any of the three data slots delays that fragment and those
following it by one slot. The radio bursts never overlap and the complete
payload arrives in every run (V5S-060).

The [retry test](../../../../../tests/protocol/vdes/M20922VdeSatRacRetries.test)
uses synthetic equipment commitments to distinguish two causes of denial.
A commitment already in force removes the only candidate before selection,
so the transmitter makes no draw for that interval. A commitment arriving
at the selected slot instead follows an observed draw. In both cases the
first usable five-slot opportunity carries the message after one, two or
three denials. Four denials exhaust the initial attempt and three retries
without a transmission. This verifies V5S-062 under A5-3.14 (pp. 155–156).

### Recovering a missing fragment after a lost acknowledgment

The [combined loss test](../../../../../tests/protocol/vdes/M20922VdeSatFeedbackLoss.test)
withholds the second Type 13 acknowledgment after the first has granted
two more subframes. The ship continues sending under that grant. If only
the acknowledgment is lost, the ship sends no duplicate data. When the
satellite also misses fragment 31 or 59, the next acknowledgment identifies
the gap and the ship repeats only that fragment, byte for byte. Each run
checks all 200 feedback bits and exactly one complete delivery. Together
with the longer [rollover test](../../../../../tests/protocol/vdes/M20922VdeSatUplinkAckRollover.test),
this verifies V5S-016 for a single Link ID 21 session under A5-3.12
(pp. 149–150).

## Priority, CRC and withdrawal

The second follow-up verified eight mandatory decisions, leaving 136 VDES
decisions open. The ten fixtures selected for this review ran 25 simulations
in each of the release and debug builds. The [observations](../../../audit/campaign/observations.csv)
identify the complementary cases behind each decision.

### Which service gets the slot?

The [arbitration fixture](../../../../../tests/protocol/vdes/M20922VdesArbitration.test)
uses the same seed and one vessel. In the first four runs, terrestrial VDE
starts looking for a random access opportunity at slot 210. The first run
establishes that VDE uses slot 390 when unopposed. The other runs introduce
designated ASM 10 ms before that slot or scripted AIS at its start. The
probe decodes the ship's transmissions on the radio medium and checks that
their airtimes do not overlap.

| Run | Requests | Transmissions in order |
|---|---|---|
| 0 | VDE | VDE 390 |
| 1 | AIS and VDE | AIS 390, VDE 666 |
| 2 | ASM and VDE | ASM 390, VDE 666 |
| 3 | All three | AIS 390, ASM 391, VDE 666 |
| 4 | AIS and ASM | AIS 390, ASM 391 |

When VDE loses the slot it starts a new search at slot 445, one 235-slot
interval after the first search. Each VDE request completes. The priority
order follows A1-2.6 and A4-4.21 (physical PDF pp. 10 and 97, V1-091–093
and V4A-097). The exact slots depend on this seed and schedule.

### Which bytes affect the checksum?

A change in the first 660 bytes of a Link ID 28 burst changes its final
CRC. A change in the first burst of a three-burst uplink affects that
burst's CRC independently of the last burst. The difference matters when
reading “datagram” in A2-1.2.5 (p. 22). Figure 6 puts the CRC before
forward error correction, and Table 10 footnote 2 refers to the packet
structure in A4-4.6 (p. 74). Annex 5 describes a multi-packet transfer
and identifies individual bursts for retry in A5-3.12 (pp. 149–150).
ARDORA therefore treats the protected unit as one packet, including its
padding, even when the session spans several packets.

The [three-burst fixture](../../../../../tests/protocol/vdes/M20922VdeSatFragmentCrc.test)
compares all 92 bytes of each transmitted Link ID 21 packet against an
independent vector. Runs 0–2 use a 170-byte application payload, changing
one bit in the first or last byte in runs 1 and 2. Runs 3 and 4 increase
the length to 214 and 215 bytes. After the four-byte segment header and
two 73-byte fragments, these lengths leave 45, one and zero bytes of filler
in the last packet. Table 89 (p. 148) specifies Type 35, so the satellite
filler is `0x23`. The ASM Message 2 vector exercises actual zero padding.
The Link ID 28 vectors also use fixed polynomial remainders with one and
three Type 35 bytes after the payload.

Reversing the input bits within each byte changes every reference CRC.
Carrying the register across the three protected blocks also gives a
different final trailer. These comparisons support CRC selection,
protected extent and input bit order (V2E-093, V2E-103 and V2E-104).
The [transmitter checks](#what-bits-reach-the-transmitter) extend this
comparison to trailer order and explain the unresolved V.42 citation.

### When does an existing grant end?

The [withdrawal fixture](../../../../../tests/protocol/vdes/M20922VdeSatWithdrawal.test)
starts with a 6,000-byte uplink on pair A, logical channel 7. The first
acknowledgment already grants a third transmission window. After 60 of 83
fragments, the fixture suppresses reception of the second acknowledgment
and sends a replacement over the radio. Both runs preserve the same
acknowledgment mask. Only the renewal field and resulting CRC differ.

With nonzero renewal the ship sends the remaining 23 fragments and the
satellite delivers the complete payload. With zero renewal the ship
reports `VDE_NO_ACK` on receipt and sends no further data through 200 s.
The satellite delivers no incomplete payload. The earlier reallocation
fixture covers transfer of the channel to a different ship or session.
Together they verify V5A-027 under A5-3.2 (p. 126). The socket result is
ARDORA's way of reporting the interruption.

### Cancellation and replacement with outstanding data

The satellite now rechecks channel availability just before sending
Message 13. A second ship can reserve an unpromised window in the random
access channel (RAC) after the first ship’s feedback has been queued.
A decision made only at queue time could renew the same resource for
both ships.

In [three Link 21 runs](../../../../../tests/protocol/vdes/M20922VdeSatReallocationField.test),
the first ship sends a 3,000-byte segment on logical channel 7. The
satellite misses the second window, leaving 12 fragments outstanding.
The fixture reads field 5 directly from the second Message 13 and follows
the remaining bursts through delivery.

| Run | Allocation at the announcement signaling channel (ASC) | Field 5 | Observed outcome |
|---|---|---:|---|
| 0 | Channel 7 remains available. | 1 | The ship retransmits there and completes the segment. |
| 1 | The missed-window limit is reached. | 0 | Transmission ends without delivery. |
| 2 | The other ship requests channel access at 114.500 s. Message 12 assigns channel 6 to the original session before Message 13. | 0 | The first ship retransmits only on channel 6. The second uses channel 7. Both deliver. |

For V5W-095, zero ends the old allocation. A separately announced
replacement survives. Moving the request to 123 s leaves channel 7 free
when the satellite sends feedback at 122.398 s, restoring field 5 to one.
The replacement requires a free channel and an additional ASC opportunity.
The coordinated profile still excludes indistinguishable rival grants.

## Satellite fragment boundaries

A complete unsigned segment includes a four-byte header. For the addressed
pair A service, M.2092-2 Tables 9 and 10 give information blocks of
597 bytes on downlink 25 and 92 bytes on uplink 21. Subtract four
CRC bytes (A2-1.2.5) and the 15-byte fragment header (Tables 77–79).
One burst carries 578 or 73 segment bytes respectively.

[The boundary fixture](../../../../../tests/protocol/vdes/M20922VdeSatFragmentBoundaries.test)
compares the grant with the transmitted session, addresses, type, ordinal
and payload size. These are segment lengths including the unsigned header.

| Link 25 run and bytes | Link 21 run and bytes | Required types | Count in start, then fragment numbers |
|---|---|---|---|
| 0 · 578 | 4 · 73 | 30 | 0 |
| 1 · 579 | 5 · 74 | 30, 32 | 1, 1 |
| 2 · 1,156 | 6 · 146 | 30, 32 | 1, 1 |
| 3 · 1,157 | 7 · 147 | 30, 31, 32 | 2, 1, 2 |

The middle rows isolate A5-3.10.7(b). The end fragment carries a single
byte at the lower boundary and a full block of segment data at the upper
boundary. One more byte requires a continuation. The probe reconstructs
the segment from the radio bytes and compares the application payload
with the single delivery. One satellite serves one ship, so these runs
make no inference about rival grants.

## Terrestrial segment types and transactions

[The type comparison](../../../../../tests/protocol/vdes/M20922VdeTerSegmentTypes.test)
checks the two high bits in the first octet of a shore-originated unsigned
segment (A4-4.29.1, Tables 54–55). The sender uses type 0. A channel
substitutes each of the other three values and recomputes the frame CRC.
The vessel must decode each altered frame. Only type 0 reaches the
unsigned service. Type 1 identifies the signed format, but the control
carries no signature. Values 2 and 3 remain reserved.

[The concurrent transfers](../../../../../tests/protocol/vdes/M20922VdeTerConcurrentSegmentIds.test)
use one shore sender and two vessels. Each 500-byte payload requires
three Link 17 bursts. The first burst of each transfer must precede
the last burst of the other. The probe reads the 14-bit ID from the
transmitted segment and checks the corresponding recipient, ID and
every application byte. The default pair is 0 and 1. Starting at 16,383
gives 16,383 and 0, exercising rollover during concurrent transfers.

A4-4.29 requires distinct IDs when transactions are concurrent. This
comparison covers local origination to different peers. A ship serializes
sends and a shore station has one active transmit session per peer.
A relay preserves the incoming sequence. The comparison leaves open
collisions involving relayed IDs or a live transfer spanning an entire
14-bit cycle.

## Boundary checks

The follow-up to the [initial qualification](../../../audit/campaign/qualification-2026-12-30.md)
initially verified five additional mandatory decisions. Nine fixtures ran in both release and debug with OMNeT++ 6.5.0 and
INET 4.8.0. Each build ran 46 selected simulations plus three configuration
rejection controls. The following claims apply to those packet-mode cases.

**CRC-32 polynomial (V2E-095).** A2-1.2.5 gives the polynomial that produces
the four check bytes at the end of a block. For all six ASM modes, three
terrestrial VDE modes and four satellite CRC-32 modes, the emitted remainder
agrees with an independent calculation. Link ID 20 uses CRC-16. The
[satellite vectors](../../../../../tests/protocol/vdes/M20922VdeSatModes.test)
also test how far a change propagates within the 2,640-byte Link ID 28
block. Changing the first payload byte invalidates the trailer even though
the last 660 bytes are untouched. The test repeats this comparison on both
sides of each 660-byte boundary and at the final payload byte. Each modified
block decodes after replacing the trailer with a remainder computed by
polynomial division. These sub-blocks belong to one transmission. The [three-burst comparison](#which-bytes-affect-the-checksum) examines separate transmissions in a session.

**ASM reservation intervals (V3W-147).** The [Table 33 sweep](../../../../../tests/protocol/vdes/M20922AsmIntervalCodes.test)
uses one two-slot ASM2 reservation announced on ASM1. Code zero reserves
the block once per frame. Codes 1 through 13 repeat it at the specified
spacing. Each run compares the Message 7 fields, the nearby mobile's
excluded slots through timeout and the shore transmission at a recurrence.
The shore rejects reserved codes 14 and 15 during configuration.

**Terrestrial grant delays (V4W-101).** With a 2.4-second frame, the
largest Table 37 delay spans 612 seconds. A five-minute bulletin would
expire during this wait, so the [controlled simplex fixture](../../../../../tests/protocol/vdes/M20922VdeTerGrantDelay.test)
uses a 20-minute bulletin. At delays 254 and 255 the vessel lacks permission
one simulation tick before the target frame and has it at the boundary and
one tick later. The transmission falls in its assigned lane during that
frame and the shore receives all 100 bytes. When a valid checksum protects
a zero delay, the vessel requests a fresh grant and succeeds with delay one.
A delay of 256 cannot fit the field and fails at shore configuration.

## Satellite access and short acknowledgments

An addressed ship requests an uplink allocation with Type 20. A5-3.10.5
specifies the random access channel (RAC) for this transmission. With the
default pair A layout, Figure 52 (p. 129) gives RAC starts at relative minute
slots 630, 1350 and 2070, consistent with the assignments in Table 68. The probe checks the complete five-slot opportunity,
including the final guard of each RAC window, against the actual 12-byte
request, 157.3125 MHz center frequency, 50 kHz bandwidth and RF start and
end. The successful segmented transfer confirms that the satellite used
the request. This covers the default placement for V5A-023 and V5W-066.
Runs 2–7 change the satellite bulletin while holding the selected opportunity
rank fixed. The first burst, last complete burst and first burst of the next
window move from slots 2880, 3050 and 3600 to slots 2882, 3052 and 3602.
The final guard stays fixed, so the next five-slot start after the last
complete burst cannot fit. This verifies V5W-066 on pair A.

Run 8 separates the request channel from the assigned data channel. The
ship requests access on pair A at 157.3125 MHz. The satellite responds
with a Type 12 grant assigning pair C to that ship. The probe checks that the
92-byte data bursts at 157.2625 MHz carry the session identifier from the
grant. Together with the timing controls, this verifies V5A-023 for the
modeled access path. It does not show a Type 20 request on pair C.
[Satellite access wire fixture](../../../../../tests/protocol/vdes/M20922VdeSatAccessWire.test)

In the second run, the ship sends acknowledged short data. Table 83
(p. 146) defines the Type 34 reply with six station records, each consisting
of a four-byte identity and a one-byte NACK flag. The satellite fills the first
record for station 244001001 and sends zeros in the other five records. The
probe compares all 25 empty-record octets and the occupied record on the actual
downlink before the ship's completion check. This qualifies V5W-104 for the
single-ship reply emitted by the current profile.
[Satellite short-data completion fixture](../../../../../tests/protocol/vdes/M20922VdeSatShortUplink.test)

## Access rules that need separate evidence

The fixed-access fixture checks the exact timing of ASM Message 7 and
contrasts an active shore reservation with a later mobile opportunity after
expiry. The scheduled-message fixture carries a two-burst Message 1 chain.
A forced decline shifts the first burst by one slot, and the next burst
follows the reservation in the transmitted opening message. These are
independent fixed and random access observations for A3-4.5.2 (V3A-006).
The [16-run access comparison](../../../../../tests/protocol/vdes/M20922AsmAccessBoundaries.test)
pairs adjacent and overlapping reservations on both ASM channels. A
two-slot random burst moves from slot 2401 to 2403 when its second slot
is occupied. A designated one-slot burst moves to 2402. A late conflict
interrupts the finite chain or prevents the scheduled recurrence, while
the adjacent controls transmit as announced. Each departure starts on
the independently rounded UTC boundary and fits its entire slot span.
This covers the modeled RATDMA, FATDMA and MITDMA profiles with UTC
available and uncoded bursts.
[Fixed access fixture](../../../../../tests/protocol/vdes/M20922AsmFatdma.test),
[Opening RATDMA fixture](../../../../../tests/protocol/vdes/M20922AsmDeliveryRatdma.test)

A3-4.5.3 (p. 43) establishes eight candidate slots as the target and
Table 19 (p. 47) note 1 says the initial set is at least eight. The prose
and the table's formula imply a starting probability of 12.5% for eight
candidates, while the maximum column gives 12 and note 2 refers to six
candidates and prints −12. The reviewed draws bracket 12.5% as a model
choice grounded in the explicit formula. A draw immediately above 12%
distinguishes the formula from an integer cap, while the six-candidate
reading would give about 16.7%. Figure 17 supplies the order for the tested
increment and decrement. The discrepancy remains on record as V3A-061.
[Live RATDMA fixture](../../../../../tests/protocol/vdes/M20922AsmLiveRatdma.test)

Terrestrial short addressed acknowledgments have a separate role
distinction. A4-4.9.3 Table 38 (p. 80) describes the assigned data signaling
channel for segmented traffic and gives RAC in the generic note on short
data. A4-4.9.5 Table 40 (p. 82) specifies the short-data roles explicitly.
A ship replies on RAC and shore replies on ASC. A test that exercises only
a ship acknowledgment verifies one role. The source exception should be
recorded when comparing both directions (V4W-118 and V4W-133).
[Controlled short-data directions fixture](../../../../../tests/protocol/vdes/M20922VdeTerControlledShortDirections.test)

Of the 150 mandatory VDES decisions outstanding at intake, 69 were
conditional and 81 had partial evidence. The decision follow-up records
carry a separate check for each row. Signal-level work dominates the
outstanding Annex 2 rows. The remaining packet-model cases include
unobserved receiver roles, opposing coverage states, narrowly exercised
slot maps and feedback following changed assignments.

## Source decisions for the pinned edition

These readings supply boundaries for draft checks. Interpretations grounded in
an explicit table or role take precedence within the selected test scope. The
listed editorial discrepancies still matter for equipment interoperability and
for extending the scope to other modes.

| Decision | Evidence-based boundary |
|---|---|
| V2E-040 | A2-1.2.3.4, p. 15, gives general satellite omission. Table 7 gives satellite ASM Link ID 4 a 16-symbol field, confirmed by its burst sum. Table 10 lists zero for its downlink modes. Construct waveform oracles for the two layouts separately. |
| V2M-018 | Table 9, pp. 25–26, gives uplink 20 zero symbols and 21–24 sixteen. In each of 21–24, subtracting ramps, syncword, pilots and net symbols leaves sixteen. Link ID 23 is future-use optional. |
| V2M-047 | A2-1.2.8, pp. 28–29, gives an octet, a 0.25 dB step and clipping limits. It leaves substep quantization open. The terrestrial model's nearest-integer conversion is a profile choice. |
| V3A-061 | A3-4.5.3, Figure 16 and Table 19 note 1 support an eight-candidate target. Use the explicit 100/N formula for the fractional profile oracle and retain the conflict with Table 19's maximum and note 2. |
| V3L-050 | Table 16's strict inequalities leave exact breakpoints unstated. Figure 15 joins at −60 dBc at 16 kHz and −70 dBc at 25 kHz, steps from 0 to −25 dBc at 8 kHz, and ends at 62.5 kHz. Any acceptance rule at the discontinuity is a separate profile choice. |
| V3W-024 | Table 25 lists FATDMA and RATDMA for Messages 2, 4 and 6. Their individual clauses describe unreserved nonperiodic RATDMA, and A3-4.5.3 identifies configured shore FATDMA. Keep that shore scope and seek clarification before generalizing the fixed-access entry to mobile designated access. |
| V4A-053 | The explicit duplex definition on p. 93 assigns the ACK a matching TDMA channel number on the other physical leg. Figure 30 repeats the lower-leg ACK label from Figure 29. The existing duplex mapping probe checks both directions against the assigned DSCH. [Duplex mapping fixture](../../../../../tests/protocol/vdes/M20922VdeTerDuplexMapping.test) |
| V4W-133 | Table 40 gives the role-specific short-addressed ACK rule, ship RAC and shore ASC. The Table 38 DSCH rule remains applicable to assigned segmented feedback. The existing short-direction evidence checks the ship side. |
| V5A-075 | Figures 52–53 place default DSCH at 600, 1320 and 2040. The slot-map gaps are 19.2, 19.2 and 21.6 s cyclically. The prose cadence of 20 s agrees with their mean. |
| V5R-019 | Figure 44 shows downlink reception at 0 and 8 ms after surface UTC with the 2 ms precompensation. Figure 45 shows uplink reception at 2 and 10 ms after surface UTC, or 0 and 8 ms after the shifted receiver epoch. The 2–8 ms prose does not uniquely specify a receive gate. |
| V5R-067 | A5-2.5.1 on p. 119 gives four columns, while its formula indexes columns 1, 3, 5 and 7. The pinned PDF shows attachment icons and exposes zero embedded files to `pdfdetach`. An authoritative table or signal vector is needed to choose the column rule. |
| V5R-098 | Continuous π/4-QPSK alternation preserves parity under even syncword spacing and flips it under odd spacing. This contradicts the two-pattern result attributed to even spacing in A5-2.10. Preserve the inconsistency and seek a waveform vector with explicit starting parity. |
| V5S-018 | Table 82 and A5-3.12 measure the mask and explicit missing-feedback retry trigger in allocated bursts, including empty positions. Keep the separate provisional-send wording about fragments visible. The rollover test includes empty positions and detects the allocated-burst trigger. [Rollover fixture](../../../../../tests/protocol/vdes/M20922VdeSatUplinkAckRollover.test) |
| V5W-032 | Table 64 gives pair E uplink 1224 at 157.2125 MHz, the midpoint of Appendix 18 channels 1024 and 1084 at 157.200 and 157.225 MHz. Table 69 repeats pair C's 157.2625 MHz. Use the supported pair E value for a draft tuning check and retain the mismatch in the edition record. |
| V5W-047 | Table 72 specifies the default five-slot sequence and full RAC burst fit, while A5-3.14 excludes the last guard slot. The model extends that grid to configurable horizons. A separate oracle is needed for intermediate start offsets when using a shorter advertised Link ID. |
