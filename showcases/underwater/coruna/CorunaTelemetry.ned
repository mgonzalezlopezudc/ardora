// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.underwater.coruna;

import ardora.applications.maritime.MarineObservationRecorder;
import ardora.node.vdes.VdesShoreStation;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;
import ardora.visualizer.canvas.vdes.PortCallVisualizer;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.visualizer.canvas.scene.GeoMapCanvasVisualizer;

// The submerged modem and VDES vessel are two parts of one ship. Their
// applications exchange the same observation locally after acoustic reception.
network CorunaTelemetry
{
    parameters:
        @display("bgb=1120,752,#d9f4e3");
        @figure[mapCredit](type=label; pos=1110,744; anchor=se; halo=true; zIndex=5; text="© Instituto Hidrográfico de la Marina  ·  Noncommercial use  ·  Not for navigation");
        @statistic[completion](source=completionResult; record=vector; interpolationmode=none);
        @statistic[slotSearch](source=racCandidateSearchStarted; record=vector; interpolationmode=none);
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=75,800;is=s");
        }
        chart: GeoMapCanvasVisualizer {
            @display("p=195,800;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=300,800;is=s");
        }
        radioMedium: VdesRadioMedium {
            @display("p=410,800;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=510,800;is=s");
        }
        recorder: MarineObservationRecorder {
            sourceModules = default("^.sensor.app[0]");
            relayModules = "^.modem.app[0] ^.ship.terApp ^.station.terApp ^.bridge.app[0]";
            sinkModule = "^.shore.app[0]";
            @display("p=610,800;is=s");
        }
        exchanges: PortCallVisualizer {
            shipModule = "^.ship";
            shoreModule = "^.station";
            @display("p=710,800;is=s");
        }
        sensor: StandardHost {
            @display("i=ardora/detailed/sensor");
        }
        modem: StandardHost {
            @display("p=820,800;i=ardora/block/acoustic_nic;is=s");
        }
        ship: VdesVessel {
            @display("i=ardora/detailed/passenger;it=92");
        }
        station: VdesShoreStation {
            @display("i=ardora/detailed/coaststation");
        }
        bridge: StandardHost {
            @display("p=940,800;i=ardora/detailed/bridge;is=s");
        }
        shore: StandardHost {
            @display("p=1050,800;i=ardora/detailed/shore;is=s");
        }
    connections:
        bridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
