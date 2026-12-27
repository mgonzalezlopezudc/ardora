// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.oceanaccess;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Experimental UWAN-like schedule-learning peer above UDP and the configured NIC.
simple UwanMacPeer extends SimpleModule like IApp
{
    parameters:
        int nodeId;
        double joinTime @unit(s) = default(0s);
        double guard @unit(s) = default(0s);
        double driftPpm = default(0); // Independent constant schedule clock rate error.
        bool randomPhase = default(false);
        bool alwaysListen = default(false); // Energy comparison.
        int queueCapacity = default(128);
        double period @unit(s) = default(5s);
        double phase @unit(s) = default(1s);
        double listenMargin @unit(s) = default(100ms);
        double maximumFrameTime @unit(s) = default(100ms);
        int initialPackets = default(0);
        int payloadBytes = default(8);
        int maxPayloadBytes = default(100);
        bool suppressSync = default(false);
        int silentCycle = default(-1); // Test loss by suppressing this transmission opportunity.
        int silentFromCycle = default(-1);
        bool suppressHello = default(false);
        double replyListen @unit(s) = default(500ms);
        @class(UwanMacPeer);
        @lifecycleSupport;
    gates:
        input payloadIn @loose; // Byte-aligned packets are queued for a later transmission.
        output payloadOut @loose; // Received payload, if connected.
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
