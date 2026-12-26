// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimeservices;

import ardora.examples.ais.AisNmeaHarbor;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.ethernet.EthernetSwitch;
import inet.node.inet.StandardHost;

// Ship 0 exports its local AIS receptions onto its simulated bridge LAN.
network BridgeNetwork extends AisNmeaHarbor
{
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=850,30");
        }
        adapter: StandardHost {
            numApps = 1;
            @display("p=60,350");
        }
        lan: EthernetSwitch {
            @display("p=220,350");
        }
        console[2]: StandardHost {
            numApps = 1;
            @display("p=400,350,row,200");
        }
    connections:
        adapter.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> lan.ethg++;
        for i=0..1 {
            lan.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> console[i].ethg++;
        }
}
