// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimecapstone;

import ardora.applications.maritime.MarineObservationRecorder;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import ardora.showcases.vdes.constellation.VdesConstellationDtn;

// The buoy gateway is attached to ship[0]'s VDE-SAT service. The sensor,
// vehicle and buoy transducers use a local Cartesian frame. The VDE radios
// use their own Earth-fixed coordinates, coupled only by the service gates.
network SmartOceanObservatory extends VdesConstellationDtn
{
    parameters:
        observationMode = default(true);
        bool capture = default(true);
    submodules:
        acousticMedium: AcousticRadioMedium {
            @display("p=75,145;is=s");
        }
        opticalMedium: OpticalRadioMedium {
            @display("p=200,145;is=s");
        }
        auv: StandardHost {
            @display("p=350,260;i=ardora/detailed/auv");
        }
        recorder: MarineObservationRecorder if capture {
            @display("p=330,145;is=s");
            sourceModules = "^.source.app[0] ^.auv.app[0]";
            sinkModule = "^.shore.app[1]";
            relayModules = "^.gateway.app[0] ^.sat[0].satApp ^.groundIngress.app[1] ^.groundRelay.app[1]";
        }
    connections allowunconnected:
        gateway.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 1ms; } <--> groundIngress.ethg++;
}
