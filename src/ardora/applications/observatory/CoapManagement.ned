// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatory;
import inet.applications.udpapp.UdpBasicApp;

// A bounded CoAP CON client or single-transaction OC-v1 bridge.
simple CoapManagement extends UdpBasicApp
{
    parameters:
        messageLength = 32B;
        string role @enum("client", "bridge");
        int sensorPort = default(1000);
        bool swapReadIds = default(false); // Negative control for the two scripted GET replies.
        @signal[responseId](type=long);
        @statistic[responseId](source=responseId;record=vector);
        @class(CoapManagement);
        @signal[responseCode](type=long);
        @signal[responseValue](type=long);
        @statistic[responseCode](source=responseCode;record=vector);
        @statistic[responseValue](source=responseValue;record=vector);
}
