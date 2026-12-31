# JANUS packet version 4 reference data

[ANEP-87 Edition A Version 2](../../../doc/project/evidence/protocol/janus/standards.md) gives the fields in Table I and the durations in Annexes B and C. Regenerate the [fixture constants](JanusReference.h) from the pinned PDF with Python 3 and pdftotext. From the project root run

```bash
python3 tests/protocol/janus/generate-reference.py '../ardora-standards/source/nato/ANEP-87 EDA V2 E.pdf' > /tmp/JanusReference.h
diff -u tests/protocol/janus/JanusReference.h /tmp/JanusReference.h
```

The generator reads the printed seconds, including the 33 s entry at Annex C index 10 where the days column disagrees. It strips the raised footnote at reservation 127. The [interval fixture](../../unit/JanusIntervals_1.test) compares all 256 durations as exact simulation times, probes every half-open boundary and checks overflow by one tick.

For the wire vectors the generator packs bits in transmission order and divides the information bits followed by eight zeros by the polynomial `0x107`. The remainder is the CRC. All three examples set Tx/Rx and clear mobility and forwarding.

| Packet | Bytes |
|---|---|
| Class 1, type 0, schedule clear, data 0x200000000 | `42 01 02 00 00 00 00 11` |
| Class 7, type 1, repeat 2, observation 42 | `46 07 06 08 00 00 2A 7B` |
| Matching follow-up, schedule and upper data octet clear | `42 07 04 00 00 00 2A 7A` |

[JanusBaselineFormat](JanusBaselineFormat.test) decodes these literal bytes. [JanusScheduledService](JanusScheduledService.test) compares the actual transmitted pair with them. [JanusIdleAccess](JanusIdleAccess.test) verifies the receiver rejects individual CRC and data bit errors and unsupported versions.
