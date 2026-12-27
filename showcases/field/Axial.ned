// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.field;

import ardora.applications.maritime.MarineObservationRecorder;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.showcases.vdes.constellation.VdesConstellationDtn;
import inet.node.ethernet.EthernetLink;

// A bottom pressure instrument reaches a surface gateway by sound or wire.
// The two satellite passes and the ground bundle service come from the
// constellation showcase. The gateway's satellite radio lives in ship[0].
network Axial extends VdesConstellationDtn
{
    parameters:
        // The sensor and buoy share a map position. Keep the synthetic
        // constellation on the left, outside the GMRT relief.
        @display("bgb=1008,360");
        @figure[chart](type=image; image="maps/field/axial"; pos=700,0; size=308,360; anchor=nw; zIndex=-1);
        @figure[heading](type=rectangle; pos=713,24; size=224,60; cornerRadius=6; fillColor=#062438; fillOpacity=0.9; lineOpacity=0);
        @figure[title](type=text; pos=726,31; anchor=nw; text="Axial Seamount"; font=,13,bold; color=white);
        @figure[siteName](type=text; pos=726,57; anchor=nw; text="Central Caldera"; font=,10,bold; color=#86e8df);
        @figure[site](type=oval; pos=857,181; anchor=center; size=12,12; fillColor=#ffbc48; lineWidth=3; lineColor=#112637);
        @figure[station](type=text; pos=857,166; anchor=s; text="Sensor and buoy"; font=,10,bold; halo=true);
        @figure[scale](type=polyline; points=717,313,717,318,766.2,318,766.2,313; lineWidth=2; lineColor=white);
        @figure[distance](type=text; pos=742,308; anchor=s; text="2 km"; font=,9,bold; color=white);
        @figure[credit](type=text; pos=854,351; anchor=s; font=,8; halo=true; text="GMRT · CC BY 4.0 · Unsuitable for navigation");
    submodules:
        acousticMedium: AcousticRadioMedium {
            @display("p=310,95;is=s");
        }
        recorder: MarineObservationRecorder {
            sourceModules = "^.source.app[0]";
            sinkModule = "^.shore.app[1]";
            relayModules = "^.gateway.app[0] ^.sat[0].satApp ^.groundIngress.app[1] ^.groundRelay.app[1]";
            @display("p=620,105;is=s");
        }
    connections allowunconnected:
        gateway.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 3ms; } <--> groundIngress.ethg++;
}
