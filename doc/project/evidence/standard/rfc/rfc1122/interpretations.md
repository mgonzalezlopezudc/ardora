# RFC 1122 applicability

**Applicable dependency.** Apply §3.2.1.3 to the [acoustic limited broadcast](../../../model/acoustic/underwater-routing-design.md). A datagram addressed to 255.255.255.255 stays on its local network. At a relay, distinguish a new UDP transmission by the application from forwarding the incoming IPv4 datagram. The probe selects the interface and a time to live of one.
