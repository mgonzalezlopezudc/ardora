// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.contactstudy;

import ardora.applications.dtn.BundleProtocolAgent;
import ardora.showcases.maritimegatewayvde.unified.UnifiedObservation;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;

// The vessel stores bundles between independently scheduled contacts.
module CollectionVessel extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=1050,75");
        }
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
}

// IP forwarding at the underwater relay and BPv7 forwarding on the vessel
// have separate state. The existing VDE paths remain available at the buoy.
network ContactStudy extends UnifiedObservation
{
    submodules:
        relay: StandardHost {
            @display("p=185,385;i=ardora/detailed/sensor");
        }
        collector: CollectionVessel {
            @display("p=460,335;i=ardora/detailed/cargo");
        }
    connections allowunconnected:
        gateway.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> collector.ethg++;
        collector.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
