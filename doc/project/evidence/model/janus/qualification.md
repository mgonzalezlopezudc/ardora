# JANUS band-wide carrier-sense qualification

ANEP-87 Edition A Version 2 §2.2.1 requires a transmitter to sense
across its full JANUS band for at least 352 chip durations before
sending a baseline packet. It also specifies a busy decision when the
power in a 16-chip observation exceeds the background estimate by
more than 3 dB.

For the band A simulation profile, the occupied band extends from
9,440 to 13,600 Hz. Each chip takes 6.25 ms, so the first decision
requires 22 consecutive 100 ms observations. In the existing
[adaptive acquisition fixture](../../../../../tests/protocol/janus/JanusAdaptiveAccess.test),
an interruption one nanosecond before the first full acquisition
requires a fresh 22-window observation before transmission.

[JanusCarrierSenseBand.test](../../../../../tests/protocol/janus/JanusCarrierSenseBand.test)
tests the same adaptive acquisition with four 40 Hz interferers in
separate runs. Every interferer starts at 2.11 s, inside the last
observation before the candidate transmission at 2.2 s.

| Band edge | Outside control | Inside blocker |
|---|---:|---:|
| Lower, 9,440 Hz | 9,415 Hz | 9,465 Hz |
| Upper, 13,600 Hz | 13,625 Hz | 13,575 Hz |

The fixture checks the sequence of observation times, the measured
power and the busy decision. Both outside controls transmit at 2.2 s.
Both inside blockers raise measured band power, make the first
decision busy and defer the packet. This establishes that the modeled
adaptive sense operation includes both edges of band A and rejects
energy just outside them. Hardware filter behavior and detection
performance remain equipment measurements.

## Source interpretations

These interpretations are tied to the archived edition. Profile choices
preserve the printed discrepancies and can be revisited if a corrected edition
clarifies them. See the table for questions that remain open.

| Decision | Status | Source basis |
|---|---|---|
| JD-048 | Open | D.000.06 Table XVIII (p. 60) and its XML (p. 61) give bits 47–56 and raw codes 0–1023. The password semantics are explicitly left for definition. Width and placement are settled, independent field meaning is unavailable. |
| JD-051 | Resolved | D.000.08 heading, Table XX caption and pseudo-XML (p. 63) agree on application 8. D.000.06 Table XVIII (p. 60) independently assigns application 6 to Get Request. The Trap table's application value of 6 cannot identify both. |
| JD-078 | Resolved | D.008.50 Table XXV (pp. 72–73) gives the AIS position request at bit 26 and WMO1 at bit 27. The pseudo-XML (p. 74) omits AIS position and sums to only 33 bits for a 34-bit block. Include the missing bit, preserving all Table XXV offsets. Table XXVII describes the channel model, which remains at bits 55–56. |
| JD-118 | Profile interpretation | D.012.51 Table XXXIX (p. 96) describes a 34-bit payload, with an 8-bit CRCLink at bits 27–34 and unused bits 49–56. The pseudo-XML substitutes 16 neighbour bits and keeps the remaining fields, totalling 42 bits despite its 34-bit declaration. Use the bit-numbered table. The D.012.51 heading, table caption and XML agree on application 51, whereas the table numeric cell repeats 50. |
| J2-114 | Profile interpretation | §2.1.7 (p. 23) scales transmitted chip duration by δ, reducing available coded symbols per fixed reservation. For index 1 at 100 Hz, 0.48 s admits 48 coded chips at δ = 1, and the Annex B table (p. 35) gives 16 payload bits after rate-1/2 coding and 8 bits of overhead. At δ = 2 there are 24 coded chips, 12 uncoded positions and 4 payload bits. Dividing the published payload result by two would give 8 and budget too many chips. Scale the symbol capacity before subtracting overhead. The Annex B prose about dividing its table result remains discrepant. |

```bash
MODE=release tests/run-test tests/protocol/janus/JanusCarrierSenseBand.test
MODE=debug tests/run-test tests/protocol/janus/JanusCarrierSenseBand.test
```
