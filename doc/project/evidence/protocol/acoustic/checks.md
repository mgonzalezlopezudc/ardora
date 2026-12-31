# Acoustic routing and dataset checks

See the [coverage ledger](../../model/acoustic/coverage.md) for executable selections.

| Check | Feature | Stimulus and observations |
| --- | --- | --- |
| AC-C-IP | AC-F-IP | Deliver ten payload bytes at MTU 68 and reject MTU 67. Inspect source and destination on receipt and correlate relay submissions by identity, depth and budget. On two PPP links, compare intact unicast forwarding at MTU 68 with limited broadcast confinement before reassembly. |
| AC-C-AODV | AC-F-AODV | Read all three routers at diameter 35. Expect network and discovery times of 14 and 28 s at 200 ms, or 2.8 and 5.6 s at 40 ms. Require a route lifetime at least twice discovery time. |
| AC-C-OLSR | AC-F-OLSR | Decode a 64-byte HELLO, TC and MID packet. Reconstruct the bytes and reject a two-byte HELLO block. Compare delivery with and without a relay and observe withdrawal after movement. |
| AC-C-JSON | AC-F-JSON | Read a valid dataset. Reject repeated nested and escaped names with duplicate diagnostics. Require parser errors for NaN, Infinity and negative Infinity. |
