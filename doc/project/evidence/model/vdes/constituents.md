# What reaches the VDES puncturer?

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [VDES standards](../../protocol/vdes/standards.md), [Transmitter qualification](qualification.md#turbo-termination)

The [constituent fixture](../../../../../tests/protocol/vdes/M20922MandatoryConstituents.test)
checks all 31 rows of Table 4 at the turbo encoder. Twelve of these also
have a radio mode. The distinction matters for Link 12, whose 972-bit
information field ends halfway through a byte. The encoder takes the
exact number of bits without adding padding or assuming a burst duration.

For each block, the fixture checks both branches before the puncturer
removes or repeats symbols. For example, on Link 11, tail pattern 6a
drops the second parity symbol of the first termination clock. An error
in that symbol leaves the transmitted bits unchanged. The fixture flips
it in a copy of the trace and requires the same comparison to detect the
error.

## How are the expected symbols obtained?

[ITU-R M.2092-2](../../standard/itu/r-m2092-2/catalog.md), February 2026,
Annex 2 §§1.2.4.1–1.2.4.4 (PDF pp. 16–21), uses the parallel encoder in
[ETSI EN 302 583 V1.2.1 §§5.3–5.3.2, Figure 5.7](https://www.etsi.org/deliver/etsi_en/302500_302599/302583/01.02.01_60/en_302583v010201p.pdf#page=15).
The two branches share a code but take different inputs. The first takes
the information block in wire order. The second reads pairs of bits from
the Table 4 array, advancing by the selected prime between pairs. VDES
defines its own block sizes, permutation and rate patterns.

For each branch, the reference divides the input polynomial by
`1 + D² + D³` over the binary field, starting at the lowest power. The
first *k* quotient coefficients give the sequence entering the three
delays. Multiplying that sequence by `1 + D + D³` and `1 + D + D² + D³`
gives the two parity streams. After *k* steps the remaining three
coefficients give the feedback inputs that return the branch to zero.
The [production encoder](../../../../../src/ardora/physicallayer/wireless/vdes/VdesTransmissionBits.cc)
instead updates three registers at each clock. Its optional trace records
the active branch, switch position, systematic input X, parity outputs
Y0 and Y1, and all three delays after the update.

## Which comparisons apply?

| Decision | Observable check |
|---|---|
| V2E-053, V2E-054 | The common DVB-SH reference checks both input sequences and both parity pairs on every data clock. Each original block differs from its reversal and its permutation. |
| V2E-059 | Both branches select information at all 451,500 data clocks across 98 blocks. The three delays match the reference after every update. |
| V2E-060 | Six feedback clocks per block return both branches to zero. In the 15 original blocks with radio modes the two branches always start termination in distinct nonzero states. |
| V2E-061, V2E-062 | Only the first branch advances for the first three tail clocks. Only the second advances for the last three. All 588 triples match in systematic, first parity, second parity order before the tail pattern. |
| V2E-065 | Links 4–21 match the Table 4 dimensions, eight primes and both pattern IDs. Links 8–10 use the suggested defaults in note 1. |
| V2E-066 | The same comparison covers Links 22–34. Each block restarts the permutation, encoder and data pattern. For example, Link 24 uses two 3,788-bit blocks, so its second block begins halfway through a byte. |
| V2E-068 | Link 34 ends at 24,960 coded bits, two consecutive 4,160-bit blocks with three symbols per data clock and no transmitted tail. Link 33 uses the same data pattern and appends the 15 symbols of tail 4a. |
| V3L-066 | For ASM Links 4–7, changing the last information bit changes exactly one interleaved bit at zero-based positions 46, 98, 454 and 34 respectively. Both complete coded streams, including their tails, are checked against the polynomial reference. |

The row comparison includes all eight primes even when the permutation
uses only a subset. For Links 4–7, 11, 17, 19–21, 25, 28 and 32 the
fixture also compares the frame interface with and without tracing to
the bit-level result, accounting for Link 19 channel fill. It supplies
synthetic inputs directly and does not assess CRC construction, radio
departures or reception. The [departure comparison](qualification.md#how-is-each-encoder-stage-checked)
checks how actual frames enter the encoder.

## Which tail patterns repeat symbols?

The [tail fixture](../../../../../tests/protocol/vdes/M20922MandatoryTurboTail.test)
isolates each of the 18 inputs to the production puncturer in turn,
setting one bit and clearing the others. This makes a misplaced copy
visible even when two adjacent outputs of a real encoder would coincide.
For each of the 22 patterns it compares the position of every output bit
and the final length. Table 6 (PDF p. 21) prints each pattern on one
line. V2E-086 therefore checks left-to-right order across all six clocks,
including the transition between branches. Reading into the next printed
row would select another pattern.

For V2E-079–082 the three worked cases on PDF p. 20 retain both parity
outputs at each clock. ID 0 sends three systematic copies throughout.
ID 1 sends three, three, two, two, two and three copies in order. ID 2
sends two throughout, whereas 2a sends one. The resulting tails have
30, 27, 24 and 18 bits respectively. No Table 4 row selects plain ID 0,
1 or 2. Those three comparisons apply only to the standalone puncturer.
Link 32 selects 2e, which repeats the systematic symbol twice and drops
selected parity symbols.
