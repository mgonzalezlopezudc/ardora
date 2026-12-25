// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.field;

import ardora.applications.maritime.MarineObservationRecorder;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;

// MS1 detects a sediment flow. The camera at MS2 wakes on application delivery.
// A separate relay gives us a controllable wait between the acoustic hops.
network Canyon
{
    parameters:
        @display("bgb=790,360,#e8f4fa");
        @figure[slope](type=polygon; points=0,315,200,300,560,202,790,190,790,360,0,360; fillColor=#96b9ac; lineOpacity=0; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=100,40;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=290,40;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=480,40;is=s");
        }
        recorder: MarineObservationRecorder {
            sourceModules = "^.ms1.app[0]";
            relayModules = "^.relay.app[0]";
            sinkModule = "^.ms2.app[0]";
            @display("p=670,40;is=s");
        }
        ms1: StandardHost {
            @display("p=680,145;i=ardora/detailed/sensor");
        }
        relay: StandardHost {
            @display("p=395,180;i=ardora/detailed/relay");
        }
        ms2: StandardHost {
            @display("p=110,252;i=ardora/detailed/sensor");
        }
}
