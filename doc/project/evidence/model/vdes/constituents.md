# What reaches the VDES puncturer?

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [VDES standards](../../protocol/vdes/standards.md), [Transmitter qualification](qualification.md#turbo-termination)

The [constituent fixture](../../../../../tests/protocol/vdes/M20922MandatoryConstituents.test)
passed in both debug and release. It checks both encoder branches before
the puncturer removes or repeats symbols. For example, on Link 11, tail pattern 6a drops the second parity
symbol of the first termination clock. An error in that symbol leaves the
transmitted bits unchanged. The fixture flips it in a copy of the trace
and requires the same comparison to detect the error.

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
| V2E-053, V2E-054 | The common DVB-SH reference checks both input sequences and both parity pairs on every data clock of the terrestrial and satellite modes. Each original block differs from its reversal and its permutation. |
| V2E-059 | Both branches select information at all 37,928 data clocks. The three delays match the reference after every update. |
| V2E-060 | Each pair finishes data in different nonzero states. Six feedback clocks per block return both branches to zero. |
| V2E-061, V2E-062 | Only the first branch advances for the first three tail clocks. Only the second advances for the last three. All 90 triples match in systematic, first parity, second parity order before the tail pattern. |
| V2E-065 | Links 4–7, 11, 17 and 19–21 use their Table 4 dimensions and selected primes. The comparison follows the selected data and tail patterns through to the scrambler input with and without tracing. |
| V2E-066 | The same comparison covers Links 25, 28 and 32. Link 28 restarts the permutation and termination for each of four blocks of 16 × 330 bits. |

The twelve modes give fifteen independently terminated blocks. The
comparison covers only prime indices reached by each row's permutation.
The remaining Table 4 rows lie outside the configured profile, including
the suggested defaults for Links 8–10 and the no-tail exception for Link
34. The fixture supplies synthetic information bytes directly to the bit
model. It does not assess CRC construction, radio departures or reception.
The [departure comparison](qualification.md#how-is-each-encoder-stage-checked)
checks how actual frames enter the encoder.
