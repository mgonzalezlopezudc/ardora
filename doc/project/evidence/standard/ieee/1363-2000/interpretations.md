# IEEE 1363-2000 applicability

**Excluded.** The [BPv7 profile](../../../protocol/bpv7/standards.md) distinguishes bundle security block handling from the choice of cryptographic primitives. The [VDES bulletin verifier](../../../../../../src/ardora/linklayer/vdes/ter/VdeTerMac.cc) uses the name P1363 for its signature representation. That implementation choice alone does not establish a profile for the 2000 edition. Revisit this decision if a security profile explicitly adopts this edition.
