// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatoryfleet;
import inet.applications.udpapp.UdpBasicApp;

simple PacketCollector extends UdpBasicApp
{
    parameters:
        int role; // 0 instrument, 1 vehicle, 2 gateway, 3 shore
        int sourceId = default(512);
        double contactEnd @unit(s) = default(9s);
        bool loseAck = default(false);
        messageLength = 36B;
        @class(PacketCollector);
}
