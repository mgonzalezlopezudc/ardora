// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.node.inet.StandardHost;
import ardora.node.vdes.VdesSatellite;
import ardora.node.vdes.VdesVessel;

module SelectorHost extends StandardHost
{
    gates:
        input terIn;
        output terOut;
        input satIn;
        output satOut;
    connections allowunconnected:
        terIn --> app[0].vdeSocketIn;
        app[0].vdeSocketOut --> terOut;
        satIn --> app[0].satSocketIn;
        app[0].satSocketOut --> satOut;
}

module SelectorVessel extends VdesVessel
{
    gates:
        input terIn;
        output terOut;
        input satIn;
        output satOut;
    connections allowunconnected:
        terIn --> terMac.appIn;
        terMac.appOut --> terOut;
        satIn --> satMac.appIn;
        satMac.appOut --> satOut;
}

module SelectorSatellite extends VdesSatellite
{
    gates:
        output groundOut;
    connections allowunconnected:
        satApp.groundOut --> groundOut;
}

module SelectorGroundBridge extends StandardHost
{
    gates:
        input groundIn;
    connections allowunconnected:
        groundIn --> app[0].localIn;
}
