// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.maritimeradio;

import inet.common.SimpleModule;

// One manual routine VHF call between two ships on channel 70. The output
// carries a complete 640-bit sequence. Use delay-only connections to peers.
// First carrier check is at callTime. A negative callTime selects the callee.
simple RoutineDsc extends SimpleModule
{
    parameters:
        int mmsi; // Nine digit ship identity.
        int peerMmsi;
        int workingChannel = default(8); // Two-digit intership channel, 8 or 72.
        double callTime @unit(s) = default(-1s);
        double busyUntil @unit(s) = default(0s); // External occupation [0,busyUntil).
        double operatorDelay @unit(s) = default(6s); // Time from decoding RQ to requesting BQ.
        bool able = default(true); // Otherwise reply unable to comply, reason busy.
        int loseFirstReplies = default(0); // At the calling receiver, discard this many BQs.
        @class(maritimeradio::RoutineDsc);
        @display("i=ardora/detailed/cargo");
    gates:
        input radioIn;
        output radioOut;
}
