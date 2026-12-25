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
    submodules:
        acousticMedium: AcousticRadioMedium {
            @display("p=295,50;is=s");
        }
        recorder: MarineObservationRecorder {
            sourceModules = "^.source.app[0]";
            sinkModule = "^.shore.app[1]";
            relayModules = "^.gateway.app[0] ^.sat[0].satApp ^.groundIngress.app[1] ^.groundRelay.app[1]";
            @display("p=610,50;is=s");
        }
    connections allowunconnected:
        gateway.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 3ms; } <--> groundIngress.ethg++;
}
