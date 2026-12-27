// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.autonomousobservatory;

import ardora.applications.maritime.MarineObservationRecorder;

import ardora.applications.underwatercooperation.CooperativePositionProbe;
import ardora.node.vdes.VdesVessel;
import ardora.node.vdes.VdesShoreStation;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;

// The dock and survey vehicle retain their EnergyMission host names.
network AutonomousObservatory
{
    parameters:
        int stations = default(3);
        **.terMac.reuseFreeDataForRac = false;
        @display("bgb=920,435;bgg=0");
        @figure[sky](type=rectangle; pos=0,0; size=920,130; fillColor=#edf6fc; lineOpacity=0; zIndex=-3);
        @figure[water](type=rectangle; pos=0,130; size=650,305; fillColor=#caeafb; lineOpacity=0; zIndex=-3);
        @figure[deep](type=rectangle; pos=0,305; size=650,130; fillColor=#a6d8ef; lineOpacity=0; zIndex=-3);
        @figure[land](type=rectangle; pos=650,130; size=270,305; fillColor=#e3ebe1; lineOpacity=0; zIndex=-3);
        @figure[sea](type=line; points=0,130,650,130; lineColor=#30789f);
        @figure[title](type=text; pos=18,16; text="AUTONOMOUS OBSERVATORY"; font=Arial,12,bold; color=#123654);
        @figure[description](type=text; pos=18,45; text="A moving front, from seabed to shore"; font=Arial,10; color=#26597a);
        @figure[access](type=text; pos=18,145; text="ACOUSTIC COLLECTION"; font=Arial,10,bold; color=#154e73);
        @figure[ter](type=text; pos=502,29; text="VDE-TER"; font=Arial,10,bold; color=#154e73);
        @figure[coast](type=text; pos=672,147; text="COASTAL CONTROL"; font=Arial,10,bold; color=#2d5849);
        @figure[stations](type=text; pos=18,317; text="SEABED ARRAY"; font=Arial,10,bold; color=#154e73);
        @figure[dock](type=text; pos=35,186; text="Berth controller"; font=Arial,10; color=#154e73);
        @figure[auv](type=text; pos=250,176; text="Survey vehicle"; font=Arial,10; color=#154e73);
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
            @display("p=703,331;is=s");
        }
        acousticMedium: AcousticRadioMedium { @display("p=785,331;is=s"); }
        radioMedium: VdesRadioMedium { @display("p=785,400;is=s"); }
        configurator: Ipv4NetworkConfigurator { @display("p=703,400;is=s"); }
        first: StandardHost { @display("p=82,248;i=ardora/detailed/anchor"); }
        second: StandardHost { @display("p=300,251;i=ardora/detailed/auv"); }
        probe: CooperativePositionProbe {
            firstMobility = "^.first.mobility";
            secondMobility = "^.second.mobility";
            @display("p=866,400;is=s");
        }
        recorder: MarineObservationRecorder { @display("p=866,331;is=s"); }
        station[stations]: StandardHost {
            @display("p=101,384,row,145;i=ardora/detailed/sensor");
        }
        relay: StandardHost { @display("p=548,339;i=ardora/detailed/acoustic_modem"); }
        buoy: StandardHost { @display("p=391,120;i=ardora/detailed/buoy"); }
        ship: VdesVessel {
            mmsi = 244001001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            @display("p=525,109;i=ardora/detailed/cargo");
        }
        baseStation: VdesShoreStation {
            mmsi = 244000001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            @display("p=711,96;i=ardora/detailed/coaststation");
        }
        shoreBridge: StandardHost { @display("p=722,232;i=ardora/detailed/bridge"); }
        shore: StandardHost { @display("p=847,232;i=ardora/detailed/shore"); }
    connections:
        shoreBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        shoreBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> buoy.ethg++;
}
