// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.oceantransfer;

import inet.applications.udpapp.UdpBasicApp;

// One systematic transmission of a 600-byte test object per start.
simple OceanParitySender extends UdpBasicApp
{
    parameters:
        string objectPayload; // Exactly 600 bytes
        bool sendParity = default(true); // Send an additional XOR of the four padded blocks
        messageLength = default(0B);
        @class(OceanParitySender);
}

// One dedicated stream, five slots. Deliver the first checksum-valid reconstruction.
simple OceanParityReceiver extends UdpBasicApp
{
    parameters:
        double maximumAge @unit(s); // Positive, exclusive age limit
        startTime = default(0s);
        sendInterval = default(0s);
        messageLength = default(0B);
        destAddresses = "";
        @class(OceanParityReceiver);
        @signal[deliveredOctet](type=long);
        @statistic[deliveredOctet](record=vector);
        @signal[blockReceived](type=long);
        @statistic[blockReceived](record=vector);
}
