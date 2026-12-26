// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimeradio;

import ardora.applications.maritimeradio.CoastalBroadcast;
import ardora.applications.maritimeradio.CoastalReceiver;
import ardora.applications.maritimeradio.RoutineDsc;

network ShipCall
{
    parameters:
        @display("bgb=650,250");
    submodules:
        caller: RoutineDsc {
            @display("p=120,100");
        }
        callee: RoutineDsc {
            @display("p=530,100");
        }
    connections:
        caller.radioOut --> { delay = 20us; } --> callee.radioIn;
        callee.radioOut --> { delay = 20us; } --> caller.radioIn;
}

network CoastalWarnings
{
    parameters:
        string service;
        @display("bgb=660,430");
    submodules:
        shore: CoastalBroadcast {
            service = parent.service;
            @display("p=100,200");
        }
        vessel[2]: CoastalReceiver {
            service = parent.service;
            mmsi = 224990081 + index;
            @display("p=500,100,c,200");
        }
    connections:
        for i=0..1 {
            shore.radioOut++ --> { delay = 1ms; } --> vessel[i].radioIn;
        }
}
