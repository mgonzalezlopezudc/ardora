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
        // Map positions on the 1100 x 528 UTM relief, selected by deployment.
        int ms1X;
        int ms1Y;
        int ms2X;
        int ms2Y;
        @display("bgb=1100,528");
        @figure[chart](type=image; image="maps/field/canyon"; pos=0,0; size=1100,528; anchor=nw; zIndex=-2);
        @figure[heading](type=rectangle; pos=18,18; size=290,80; cornerRadius=7; fillColor=#062438; fillOpacity=0.9; lineOpacity=0);
        @figure[title](type=text; pos=35,29; anchor=nw; text="Monterey Canyon"; font=,16,bold; color=white);
        @figure[route](type=text; pos=35,64; anchor=nw; text="Alert    MS1 → relay → MS2"; font=,11,bold; color=#86e8df);
        @figure[scale](type=polyline; points=24,494,24,500,153.4,500,153.4,494; lineWidth=3; lineColor=white);
        @figure[distance](type=text; pos=89,488; anchor=s; text="1 km"; font=,11,bold; color=white);
        @figure[credit](type=label; pos=1082,512; anchor=se; halo=true; text="Relief from USGS, CSUMB and MBARI · Unsuitable for navigation");
        *.mobility.updateDisplayString = false;
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=150,578;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=410,578;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=670,578;is=s");
        }
        recorder: MarineObservationRecorder {
            sourceModules = "^.ms1.app[0]";
            relayModules = "^.relay.app[0]";
            sinkModule = "^.ms2.app[0]";
            @display("p=930,578;is=s");
        }
        ms1: StandardHost {
            @display("p=$ms1X,$ms1Y;i=ardora/detailed/sensor");
        }
        relay: StandardHost {
            @display("p=539,284;i=ardora/detailed/relay");
        }
        ms2: StandardHost {
            @display("p=$ms2X,$ms2Y;i=ardora/detailed/sensor");
        }
}
