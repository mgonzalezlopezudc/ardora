//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package ardora.showcases.vdes.constellation;

import ardora.applications.dtn.BundleProtocolAgent;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import ardora.node.vdes.VdesSatellite;
import ardora.node.vdes.VdesVessel;
import ardora.linklayer.vdes.ter.VdeTerMac;
import ardora.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;
import ardora.visualizer.osg.scene.VdesOsgVisualizer;

// Satellite forwarding validated observations to a ground DTN relay.
module ConstellationSatellite extends VdesSatellite
{
    parameters:
        bool observationMode = default(false);
    gates:
        output groundOut; // Validated observations sent to the ground DTN ingress.
    connections allowunconnected:
        satApp.groundOut --> groundOut if observationMode;
}

module ConstellationVessel extends VdesVessel
{
    parameters:
        bool externalSat = default(false);
    gates:
        input satIn;
        output satOut;
    connections allowunconnected:
        satIn --> satMac.appIn if externalSat;
        satMac.appOut --> satOut if externalSat;
}

module ConstellationGateway extends StandardHost
{
    gates:
        input satIn;
        output satOut;
    submodules:
        terMac: VdeTerMac {
            @display("p=1050,525");
        }
    connections allowunconnected:
        satIn --> app[0].satSocketIn;
        app[0].satSocketOut --> satOut;
        app[0].vdeSocketOut --> terMac.appIn;
        terMac.appOut --> app[0].vdeSocketIn;
}

module ConstellationGroundIngress extends StandardHost
{
    gates:
        input groundIn;
        input secondGroundIn;
    connections allowunconnected:
        groundIn --> app[0].localIn;
        secondGroundIn --> app[1].localIn if parent.twoPassDelivery;
}

// Ground station hosting a BPv7 BundleProtocolAgent and UDP CLA that buffers
// satellite-downlinked observations for scheduled delivery to shore.
module ConstellationGroundRelay extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=1050,75");
        }
        terMac: VdeTerMac if parent.observationMode {
            @display("p=1050,525");
        }
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
        app[1].dtnRequestOut --> agent.producerIn++ if parent.observationMode;
        agent.producerOut++ --> app[1].dtnResultIn if parent.observationMode;
        app[1].vdeSocketOut --> terMac.appIn if parent.observationMode;
        terMac.appOut --> app[1].vdeSocketIn if parent.observationMode;
}

// Coastal shore host hosting a BPv7 BundleProtocolAgent and MarineDtnObservationSink.
module ConstellationShore extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=1050,75");
        }
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
        app[1].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[1].bundleIn;
}

// Two-satellite LEO VDE-SAT constellation demonstrating pass handover (sat[0] -> sat[1]),
// multi-satellite 3D VDE-SAT arcs in VdesOsgVisualizer, and BPv7 DTN store-and-forward
// delivery to shore.
network VdesConstellationDtn
{
    parameters:
        int utcEpochSeconds = default(946684800);
        int numSatellites = default(2); // Number of satellite trajectories supplied by the configuration.
        bool enable3d = default(false);
        bool observationMode = default(false);
        bool twoPassDelivery = default(false); // Add a second satellite feed for the same vessel.
        @display("bgb=700,360");
        @figure[spaceBand](type=rectangle; pos=0,0; size=700,120; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,120; size=700,240; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,120,700,120; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=105,40;is=s");
        }
        radioMedium: VdesSatelliteRadioMedium {
            @display("p=245,40;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=615,300;is=s");
        }
        visualizer: VdesOsgVisualizer if enable3d {
            @display("p=90,95;is=s");
        }
        sat[numSatellites]: ConstellationSatellite {
            observationMode = parent.observationMode && (index == 0 || (index == 1 && parent.twoPassDelivery));
            utcEpochSeconds = parent.utcEpochSeconds;
            hasSatApp = true;
            mobility.typename = "VdesSatelliteTrajectory";
            @display("p=410,55,row,160;i=ardora/detailed/satellite");
        }
        ship[2]: ConstellationVessel {
            mmsi = 244001001 + index;
            utcEpochSeconds = parent.utcEpochSeconds;
            enableSat = true;
            externalSat = parent.observationMode && index == 0;
            hasSatApp = !externalSat;
            aisProfile = "scripted";
            mobility.initialX = 6378137m;
            mobility.initialY = index * 120m;
            @display("p=185,210,row,120;i=ardora/detailed/cargo");
        }
        groundRelay: ConstellationGroundRelay {
            @display("p=480,220;i=ardora/detailed/ground_station");
        }
        source: StandardHost if observationMode {
            @display("p=60,300;i=ardora/detailed/sensor");
        }
        gateway: ConstellationGateway if observationMode {
            @display("p=185,300;i=ardora/detailed/buoy");
        }
        groundIngress: ConstellationGroundIngress if observationMode {
            @display("p=480,300;i=ardora/detailed/bridge");
        }
        shore: ConstellationShore {
            @display("p=615,210;i=ardora/detailed/dtn_server");
        }
    connections allowunconnected:
        groundRelay.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 1ms; } <--> shore.ethg++;
        source.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> gateway.ethg++ if observationMode;
        groundIngress.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> groundRelay.ethg++ if observationMode;
        gateway.satOut --> ship[0].satIn if observationMode;
        ship[0].satOut --> gateway.satIn if observationMode;
        sat[0].groundOut --> ned.DelayChannel { delay = 2s; } --> groundIngress.groundIn if observationMode;
        sat[1].groundOut --> ned.DelayChannel { delay = 2s; } --> groundIngress.secondGroundIn if observationMode && twoPassDelivery;
}
