// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.maritimeservices;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Experimental IEC 61162-450 bridge profile. A configured recorder makes
// this endpoint a sender. A listener checks each datagram before display.
// Only sentences with a simulation creation time contribute to mean display age.
simple BridgeNmeaApp extends SimpleModule like IApp
{
    parameters:
        string recorderModule = default(""); // Path to an AisNmeaRecorder emitting received sentences only.
        string group = default("239.192.0.2"); // Exercise multicast group.
        int port = default(60002);
        double displayDelay @unit(s) = default(0s); // Time from UDP reception to consumption.
        @class(BridgeNmeaApp);
        @display("i=ardora/block/nmea_stream");
    gates:
        input socketIn;
        output socketOut;
}
