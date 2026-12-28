// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatoryviiimac;

import inet.linklayer.base.MacProtocolBase;
import inet.linklayer.contract.IMacProtocol;

// Each transmission advertises the time until the next opportunity.
// Neighbors listen around that arrival and request HELLO after a miss.
simple UwanIpv4 extends MacProtocolBase like IMacProtocol
{
    parameters:
        string address = default("auto"); // Unique unicast MAC address.
        int mtu @unit(B) = default(256B); // Maximum network packet size.
        double bitrate @unit(bps); // Fixed physical rate.
        double period @unit(s) = default(1s); // Local transmission cycle.
        double phase @unit(s); // Time from joining to first SYNC.
        double joinTime @unit(s) = default(0s); // Initial sleep.
        double driftPpm = default(0); // Free-running schedule oscillator error.
        double listenMargin @unit(s) = default(5ms); // Allowance on both sides.
        double guard @unit(s) = default(0s); // Optional separation from receptions.
        double maxPropagation @unit(s) = default(150ms); // One way.
        int domainSize = default(3); // Available transmission slots.
        int silentCycle = default(-1); // Suppress one opportunity for a loss trial.
        @class(ObservatoryViiiUwanIpv4);
        @display("i=ardora/block/acoustic_mac");
}
