# RFC 791 applicability

**Applicable dependency.** The [acoustic routing overlay](../../../model/acoustic/underwater-routing-design.md) uses the 68-byte forwarding minimum in §3.2 as its lower bound for the IPv4 interface MTU. Check that boundary in the overlay configuration. The choice to set the do-not-fragment flag belongs to the probe. The evidence does not cover general fragment reassembly.
