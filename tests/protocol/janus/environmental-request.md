# Check the environmental request at the peer

Run `MODE=release tests/run-test tests/protocol/janus/JanusEnvironmentalRequest.test`
and repeat with `MODE=debug`. The [seven runs](JanusEnvironmentalRequest.test)
use the [008-50 interpretation](../../../doc/project/evidence/protocol/janus/standards.md)
and [independent vectors](../../../doc/project/evidence/protocol/janus/checks.md).

Check the baseline bytes before interpreting the station selection at 3.4 s.
Runs 0–2 request BATHY, VELO and both. Runs 3–4 add unsupported AIS
or WMO1 with a valid CRC. Distinguish their flags to detect an omitted
bit 26. Run 5 supplies a bad CRC. Check radio completion before expecting
no application delivery.

Run 6 repeats the BATHY selection from run 0, changing all four fields
after bit 32. This catches a requester or decoder that always uses the
first set of values. ANEP-87 Edition A Version 2, Tables XXV–XXVII
(PDF pages 72–74), gives the following encoding.

| Bits | Field | Raw bits | Meaning |
| --- | --- | --- | --- |
| 33–36 | PHY | `0011` | MFSK with Hadamard coding, MF |
| 37–44 | Sound velocity | `01100101` | 101 / 2 + 1420.5 = 1471 m/s |
| 45–54 | Time | `0110100100` | 420 / 60 − 2 = 5 minutes into the quarter hour |
| 55–56 | Channel | `01` | Wide-sense stationary without uncorrelated scattering |

Concatenating these bits gives `36 56 91`. Append them to the unchanged
prefix `42 08 c8 08` and compute the Table I CRC (PDF page 17) by dividing
the 56 bits followed by eight zeros by the polynomial `0x107` over GF(2).
The remainder is `55`, so both the transmission at 2.2 s and the delivery
at 3.4 s must contain `42 08 c8 08 36 56 91 55`. The time and PHY codes
describe the request. The baseline still travels over Band A, and the
test ends at station selection without assuming a response format.
