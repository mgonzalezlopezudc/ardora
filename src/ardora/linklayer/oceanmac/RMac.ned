// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.linklayer.oceanmac;

import inet.linklayer.base.MacProtocolBase;
import inet.linklayer.contract.IMacProtocol;

// Reservation-based R-MAC for stationary acoustic neighbors. Discovery,
// replies and schedule announcements each occupy one setup round. Choose
// distinct setup slots and avoid overlapping mapped R-windows at each node.
simple RMac extends MacProtocolBase like IMacProtocol
{
    parameters:
        string address = default("auto"); // Unicast address, also used to identify a neighbor.
        int mtu @unit(B) = default(198B); // All DATA frames are padded to this payload size.
        double bitrate @unit(bps); // Fixed physical-layer bitrate.
        int setupIndex; // Zero-based slot for this station in each setup round.
        int setupSlots = default(4); // Number of slots per setup round.
        double setupSlot @unit(s) = default(500ms); // Includes a propagation allowance.
        double maxPropagation @unit(s) = default(200ms); // Largest accepted one-way path delay.
        double period @unit(s) = default(1s); // Shared listen and sleep cycle.
        double phase @unit(s); // Offset to this station's first listen window after setup.
        double listen @unit(s) = default(150ms); // Includes a leading ACK-REV window one control frame long.
        int maxBurst = default(4); // Maximum number of same-destination frames per reservation, 1 to 32.
        int maxRetries = default(2); // Additional attempts after missing a grant or burst acknowledgment.
        string serviceModule = default(""); // Native group service, empty selects IPv4.
        double refreshInterval @unit(s) = default(0s); // Quiet boundary for new discovery, zero disables.
        bool member @mutable = default(true); // Applied at the next discovery round.
        double grantGuard @unit(s) = default(0s); // Tolerance on either side of nominal DATA.
        bool useLocalClock = default(false); // Require a valid fit and local DATA timer.
        @class(RMac);
        @display("i=ardora/block/acoustic_mac");
}
