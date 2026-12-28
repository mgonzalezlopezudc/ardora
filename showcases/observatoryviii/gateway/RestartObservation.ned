// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.observatoryviii.gateway;

import ardora.applications.dtn.BundleProtocolAgent;
import ardora.applications.dtn.security.BundleSecurity;
import ardora.applications.maritimevderecording.MarineBearerRecorder;
import inet.common.scenario.ScenarioManager;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import ardora.node.vdes.VdesShoreStation;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import ardora.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;
import ardora.showcases.maritimegatewayvde.adaptive.AdaptiveGroundBridge;
import ardora.showcases.maritimegatewayvde.adaptive.AdaptiveSatellite;
import ardora.showcases.maritimegatewayvde.adaptive.AdaptiveSurfaceGateway;
import ardora.showcases.maritimegatewayvde.adaptive.AdaptiveVessel;

network RestartObservation
{
    parameters:
        @display("bgb=740,440");
        *.mobility.updateDisplayString = false;
    submodules:
        scenarioManager: ScenarioManager;
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=105,65;is=s");
        }
        radioMedium: VdesSatelliteRadioMedium {
            @display("p=255,65;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=70,175;is=s");
        }
        opticalMedium: OpticalRadioMedium {
            @display("p=170,175;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=350,65;is=s");
        }
        recorder: MarineBearerRecorder {
            @display("p=390,400;is=s");
        }
        dtnRecorder: MarineBearerRecorder {
            @display("p=540,400;is=s");
        }
        source: StandardHost {
            @display("p=95,335;i=ardora/detailed/sensor");
        }
        gateway: ProtectedSurfaceGateway {
            @display("p=280,335;i=ardora/detailed/buoy");
        }
        vessel: AdaptiveVessel {
            mmsi = 244001001;
            enableTer = true;
            enableSat = true;
            aisProfile = "scripted";
            mobility.initialX = 6378137m;
            @display("p=280,222;i=ardora/detailed/cargo");
        }
        satellite: AdaptiveSatellite {
            hasSatApp = true;
            mobility.initialX = 6978137m;
            @display("p=435,72;i=ardora/detailed/satellite");
        }
        baseStation: VdesShoreStation {
            mmsi = 244000001;
            enableTer = true;
            hasTerApp = true;
            mobility.initialX = 6378137m;
            mobility.initialY = 200m;
            @display("p=480,215;i=ardora/detailed/coaststation");
        }
        groundBridge: AdaptiveGroundBridge {
            @display("p=635,72;i=ardora/detailed/ground_station");
        }
        terBridge: StandardHost {
            @display("p=635,215;i=ardora/detailed/bridge");
        }
        shore: ProtectedShore {
            @display("p=635,335;i=ardora/detailed/dtn_server");
        }
    connections allowunconnected:
        gateway.ethg++ <--> EthernetLink { datarate = 10Mbps; delay = 100ms; } <--> shore.ethg++;
        groundBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        terBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        gateway.terOut --> vessel.terIn;
        vessel.terOut --> gateway.terIn;
        gateway.satOut --> vessel.satIn;
        vessel.satOut --> gateway.satIn;
        satellite.groundOut --> groundPath: ned.DelayChannel { delay = 2s; } --> groundBridge.groundIn;
}
