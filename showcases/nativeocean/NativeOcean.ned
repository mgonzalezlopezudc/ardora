// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.nativeocean;

import ardora.applications.oceanaccess.OceanAuction;
import inet.node.base.LinkLayerNodeBase;
import inet.common.scenario.ScenarioManager;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.networklayer.oceanrouting.NativeOceanRouting;

simple NativeOceanProbe
{
    parameters:
        bool origin = default(false);
        double startTime @unit(s) = default(20s);
        int payloadBytes @unit(B) = default(36B);
        int offers = default(1);
        double spacing @unit(s) = default(30s);
        @class(NativeOceanProbe);
    gates:
        input in;
        output out;
}

module OceanStation extends LinkLayerNodeBase
{
    parameters:
        bool auctionEnabled = default(false);
        numWlanInterfaces = 1;
    submodules:
        route: NativeOceanRouting;
        probe: NativeOceanProbe;
        auction: OceanAuction if auctionEnabled;
    connections allowunconnected:
        route.ifIn <-- cb.out++;
        route.ifOut --> cb.in++;
        route.payloadIn <-- probe.out;
        route.payloadOut --> probe.in;
        route.groupIn <-- auction.out if auctionEnabled;
        route.groupOut --> auction.in if auctionEnabled;
}

network NativeOcean
{
    parameters:
        int count = default(2);
    submodules:
        scenarioManager: ScenarioManager;
        acousticMedium: AcousticRadioMedium;
        peer[count]: OceanStation;
}
