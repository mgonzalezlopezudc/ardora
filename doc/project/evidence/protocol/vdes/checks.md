# VDES checks

> **Kind:** procedure · **Status:** current · **Seal:** none · **Owns:** VDES-C-* · **Stands on:** [Feature map](features.md)

Pick a request and find the event that would prove it succeeded. Use the
ledger to check which parts of the procedure a fixture actually exercises.

| Check | Feature | Stimulus and observations |
| --- | --- | --- |
| VDES-C-PRIORITY | VDES-F-PRIORITY | Offer competing AIS and ASM traffic in both orders. Observe actual RF occupancy and the first opportunity after release. Repeat with terrestrial VDE contending for the equipment. |
| VDES-C-SHIP | VDES-F-SHIP | Reserve successive opportunities for AIS, ASM and TER. Check that SAT waits for the first free opportunity. Compare simultaneous requests for all four services separately. |
| VDES-C-FRAME | VDES-F-FRAME | Construct an independent 48-byte block with a 56-bit header and 32-bit CRC. Compare the remaining 296 bits including any padding. Change padding and integrity separately. |
| VDES-C-TIMING | VDES-F-TIMING | Measure Link ID 1 RF time as 248 / 9600 s within a 60 / 2250 s slot. Compare multislot occupancy and check a busy final slot separately. |
| VDES-C-ACCESS | VDES-F-ACCESS | Vary the candidate count from seven to eight and force a declined attempt. For a chain, follow the announced slot starts and lengths through final delivery. |
| VDES-C-LOAD | VDES-F-LOAD | Compare loads of 224 and 225 slots, then 675 and 676. Measure the next queued departure relative to the preceding RF interval. |
| VDES-C-ADDRESS | VDES-F-ADDRESS | Suppress a reply. Inspect the ACK channel, session identity and retry traffic against a successful exchange. |
| VDES-C-TER | VDES-F-TER | Compare 496 / 19200 and 1984 / 76800 seconds of RF with different capacities. Acquire a bulletin on each leg in isolation and observe mobile access. Compare 3,006 and 3,007 bytes in both directions and replace a renewal with EDN 3. Remove a final ACK or one compound constituent and check the response deadline and renewed access. |
| VDES-C-SAT | VDES-F-SAT | Trace the announced channel through allocation and compare received segment bytes with the offered payload. Check allocated positions and both ACK masks, the next short downlink after a reply or timeout, and decoded bulletin identities under interference. |
| VDES-C-SHARING | VDES-F-SHARING | Compare pair C opportunities with and without a terrestrial claim and observe the occupied resource at reception. Without shore reservations, hold ship traffic fixed and compare both services across shared downlink powers, satellite silence for application data and exclusive operation. |
