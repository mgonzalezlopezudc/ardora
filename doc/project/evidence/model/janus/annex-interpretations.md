# JANUS Annex interpretations

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS standards](../../protocol/janus/standards.md)

The model uses ANEP-87 Edition A Version 2. Page numbers count physical PDF pages from one.

## Environmental reports (008-50)

D.008.50 (pp. 72–74) gives examples of BATHY and VELO reports and requests
other reports, but does not define a JANUS response packet encoding for those
reports or how to serialize the examples into JANUS cargo. Configured endpoints use the private `ARDORA-ENV1` text format to exchange
one observation for each selected BATHY or VELO flag. A full profile
requires additional measurements and an agreed report encoding. Mixed requests containing
unsupported selections do not receive a partial private response. Generic Text
Chat has no transaction reference for this exchange and matching the selection
and an outstanding request cannot distinguish a delayed matching response.

## JD-048 password

D.000.06 Table XVIII (p. 60) places the OID password in bits 47–56, with
raw values 0–1023, but marks its meaning as to be defined. The model can
transport this raw value without assigning authentication semantics. The
[codec test](../../../../../tests/unit/JanusAnnexBoundaries_1.test) compares the maximum
code to literal bytes and rejects 1024. The [layout test](../../../../../tests/unit/JanusAnnexD_1.test) checks the translator vector below.

## JD-118 translator response

D.012.51 Table XXXIX (p. 96) places an eight-bit CRCLink in bits 27–34 and
leaves bits 49–56 unused. Its pseudo-XML instead inserts a 16-bit neighbour
field alongside the remaining fields, totalling 42 bits despite declaring 34.
The model follows the bit-numbered table and application type 51. The table's
numeric type cell says 50 while its caption and XML say 51. The neighbour
field cannot fit without changing the table's layout. An independent example
from the standard would be needed to resolve this conflict.

## J2-114 scaled chips

Annex B (p. 35) gives a capacity formula with the overhead subtracted after
scaling, but also says to divide the tabulated transferred bits by the chip
multiplier. At index 1 and 100 Hz, 0.48 seconds gives 48 transmitted chips at
multiplier 1, corresponding to 24 uncoded positions and 16 payload bits, as in
the table. At multiplier 2, the same time permits 24 transmitted chips, or 12
uncoded positions. Subtracting eight overhead bits leaves four payload bits.
Dividing the table's 16 payload bits by two instead gives eight, which would
require 32 transmitted chips including overhead and exceed the reservation.
The model scales chip capacity before subtracting overhead. The conflicting
prose remains unresolved as a standards question. The [cargo test](../../../../../tests/unit/JanusAnnexBoundaries_1.test)
checks the same distinction for four octets in Band C at double chip duration.
Index 7 falls short by 160 ms and index 8 fits exactly.
