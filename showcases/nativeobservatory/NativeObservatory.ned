// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.nativeobservatory;

import ardora.applications.nativeobservatory.NativeContact;
import ardora.applications.nativeobservatory.Landing;
import ardora.networklayer.oceanrouting.NativeOceanRouting;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.node.base.LinkLayerNodeBase;

module ContactStation extends LinkLayerNodeBase
{
    parameters:
        int side;
        int vehicles;
        int vehicle;
        int station;
        double east @unit(m) = station == 0 ? 51m : station == 1 ? 50m : 50m + ((station - 2) % side - (side - 1) / 2) * 5m;
        double south @unit(m) = station == 0 ? 47m : station == 1 ? 20m : 50m + (floor((station - 2) / side) - (side - 1) / 2) * 5m;
        double depth @unit(m) = station == 0 ? 7m : station == 1 ? 5m : 10m;
        numWlanInterfaces = 1;
    gates:
        output uplink @allowUnconnected;
    submodules:
        route: NativeOceanRouting {
            nodeId = parent.station < 2 ? 513 + parent.station : parent.vehicle + (parent.station - 2) * parent.vehicles;
            depth = parent.depth;
            sink = parent.station == 0;
        }
        contact: NativeContact {
            station = parent.station;
            vehicle = parent.vehicle;
            vehicles = parent.vehicles;
            side = parent.side;
        }
    connections allowunconnected:
        route.ifIn <-- cb.out++;
        route.ifOut --> cb.in++;
        route.payloadIn <-- contact.payloadOut;
        route.payloadOut --> contact.payloadIn;
        route.groupIn <-- contact.groupOut;
        route.groupOut --> contact.groupIn;
        contact.uplink --> uplink if station == 1;
}

module Sector
{
    parameters:
        int side;
        int vehicles;
        int vehicle;
    gates:
        output uplink;
    submodules:
        acousticMedium: AcousticRadioMedium;
        peer[side * side + 2]: ContactStation {
            side = parent.side;
            vehicles = parent.vehicles;
            vehicle = parent.vehicle;
            station = index;
        }
    connections allowunconnected:
        peer[1].uplink --> uplink;
}

network NativeObservatory
{
    parameters:
        int side = default(2);
        int vehicles = default(1);
        int gateways = default(1);
    submodules:
        sector[vehicles]: Sector {
            side = parent.side;
            vehicles = parent.vehicles;
            vehicle = index + 1;
        }
        landing[gateways]: Landing {
            gateway = index + 1;
        }
        shore: Landing;
    connections allowunconnected:
        for i=0..vehicles-1 {
            sector[i].uplink --> landing[int(i / 4)].in++;
        }
        for i=0..gateways-1 {
            landing[i].out --> ned.DatarateChannel { datarate = 1Mbps; delay = 40ms; } --> shore.in++;
        }
}
