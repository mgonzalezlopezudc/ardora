// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.vdes;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Install as the satApp of a VdesSatellite to forward addressed ship-to-ship
// segments. Each configured vessel is reachable through this satellite.
// The two transfers have independent acknowledgments. A successful uplink
// does not guarantee delivery if the downlink is busy or the vessel is absent.
// Short messages and broadcasts are outside this service.
simple VdeSatSegmentRelay extends SimpleModule like IApp
{
    parameters:
        string destinations; // Space-separated destination MMSIs served on the downlink.
        @class(vdes::sat::VdeSatSegmentRelay);
        @signal[downlinkResult](type=long); // VdeServiceResult for each completed forwarding request.
        @signal[unroutedSegment](type=long); // Destination of each segment without a route.
        @statistic[downlinkResult](record=count,vector);
        @statistic[unroutedSegment](record=count,vector);
        @display("i=ardora/block/vdes_traffic");
    gates:
        input socketIn; // Reassembled uplinks and service outcomes.
        output socketOut; // Binding and addressed downlink requests.
}
