// SPDX-License-Identifier: LGPL-3.0-or-later

import ardora.applications.dtn.BundleProtocolAgent;
import ardora.linklayer.vdes.ter.VdeTerMac;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;

module ObservationBundleGatewayHost extends StandardHost
{
    parameters:
        numApps = 2;
        double resultDelay @unit(s);
    submodules:
        agent: BundleProtocolAgent;
        ter: VdeTerMac;
    connections allowunconnected:
        app[0].dtnRequestOut --> agent.producerIn++;
        agent.producerOut++ --> ned.DelayChannel { delay = parent.resultDelay; } --> app[0].dtnResultIn;
        app[1].bundleOut --> agent.bundleIn;
        app[0].vdeSocketOut --> ter.appIn;
        ter.appOut --> app[0].vdeSocketIn;
}

module ObservationBundleShoreHost extends StandardHost
{
    parameters:
        numApps = 2;
    submodules:
        agent: BundleProtocolAgent;
    connections:
        app[0].bundleOut --> agent.bundleIn;
        app[1].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[1].bundleIn;
}

network ObservationBundleLink
{
    types:
        channel Wire extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = 1ms;
        }
    submodules:
        configurator: Ipv4NetworkConfigurator;
        sensor: StandardHost;
        gateway: ObservationBundleGatewayHost;
        shore: ObservationBundleShoreHost;
    connections:
        sensor.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> gateway.ethg++;
        gateway.pppg++ <--> Wire <--> shore.pppg++;
}
