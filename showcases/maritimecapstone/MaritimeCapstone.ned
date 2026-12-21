// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimecapstone;

import ardora.applications.dtn.BundleProtocolAgent;
import ardora.applications.ranging.exchange.RuntimeRangePositionEstimator;
import ardora.applications.ranging.exchange.SyntheticRangingEndpoint;
import ardora.applications.ranging.runtime.RuntimePositionAdapter;
import inet.clock.model.OscillatorBasedClock;
import ardora.linklayer.vdes.ter.VdeTerMac;
import inet.mobility.contract.IMobility;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import ardora.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import ardora.visualizer.osg.scene.MaritimeOsgVisualizer;

module CapstoneDtnBuoy extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=480,120");
        }
        terMac: VdeTerMac {
            @display("p=480,220");
        }
    connections allowunconnected:
        app[0].dtnRequestOut --> agent.producerIn++;
        agent.producerOut++ --> app[0].dtnResultIn;
        app[1].bundleOut --> agent.bundleIn;
        app[0].vdeSocketOut --> terMac.appIn;
        terMac.appOut --> app[0].vdeSocketIn;
}

module CapstoneDtnShore extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=480,120");
        }
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
        app[1].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[1].bundleIn;
}

network MaritimeCapstoneNetwork
{
    parameters:
        bool enable3d = default(false);
        @display("bgb=700,400");
        @figure[airBand](type=rectangle; pos=0,0; size=700,130; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,130; size=700,270; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,130,700,130; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=220,50;is=s");
        }
        opticalMedium: OpticalRadioMedium {
            @display("p=360,50;is=s");
        }
        visualizer: MaritimeOsgVisualizer if enable3d {
            @display("p=520,50;is=s");
        }
        sensor: StandardHost {
            @display("p=120,310;i=ardora/detailed/sensor");
        }
        auv: StandardHost {
            @display("p=120,210;i=ardora/detailed/auv");
        }
        buoy: CapstoneDtnBuoy {
            @display("p=340,130;i=ardora/detailed/buoy");
        }
        shore: CapstoneDtnShore {
            @display("p=580,112;i=ardora/detailed/dtn_server");
        }
    connections allowunconnected:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}

network MaritimeCapstoneMultiHop
{
    parameters:
        bool enable3d = default(false);
        @display("bgb=700,400");
        @figure[airBand](type=rectangle; pos=0,0; size=700,120; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,120; size=700,280; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,120,700,120; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=240,50;is=s");
        }
        visualizer: MaritimeOsgVisualizer if enable3d {
            @display("p=440,50;is=s");
        }
        deepAuv: StandardHost {
            @display("p=120,320;i=ardora/detailed/auv");
        }
        relay: StandardHost {
            @display("p=340,220;i=ardora/detailed/relay");
        }
        buoy: StandardHost {
            @display("p=560,120;i=ardora/detailed/buoy");
        }
}

module CapstoneRangingAnchor
{
    parameters:
        @networkNode;
        @display("i=ardora/detailed/anchor");
    submodules:
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=100,90;is=s");
        }
        clock: OscillatorBasedClock {
            @display("p=100,180;is=s");
        }
        radio: GenericRadio {
            @display("p=300,240;i=ardora/block/acoustic_radio");
        }
        endpoint: SyntheticRangingEndpoint {
            @display("p=300,100");
        }
    connections allowunconnected:
        endpoint.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> endpoint.radioIn;
}

module CapstoneLocalizedRelay extends StandardHost
{
    submodules:
        clock: OscillatorBasedClock {
            @display("p=125,320;is=s");
        }
        rangingRadio: GenericRadio {
            @display("p=1100,400;i=ardora/block/acoustic_radio");
        }
        endpoint: SyntheticRangingEndpoint {
            @display("p=1100,310");
        }
        estimator: RuntimeRangePositionEstimator {
            @display("p=1100,220");
        }
        positionAdapter: RuntimePositionAdapter {
            @display("p=1100,130");
        }
    connections allowunconnected:
        endpoint.radioOut --> rangingRadio.upperLayerIn;
        rangingRadio.upperLayerOut --> endpoint.radioIn;
}

network MaritimeCapstoneLocalizedVbf
{
    parameters:
        bool enable3d = default(false);
        @display("bgb=700,420");
        @figure[airBand](type=rectangle; pos=0,0; size=700,120; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,120; size=700,300; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,120,700,120; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=220,50;is=s");
        }
        rangingMedium: AcousticRadioMedium {
            @display("p=360,50;is=s");
        }
        visualizer: MaritimeOsgVisualizer if enable3d {
            @display("p=520,50;is=s");
        }
        anchorA: CapstoneRangingAnchor {
            @display("p=80,150;i=ardora/detailed/anchor");
        }
        anchorB: CapstoneRangingAnchor {
            @display("p=160,150;i=ardora/detailed/anchor");
        }
        anchorC: CapstoneRangingAnchor {
            @display("p=80,220;i=ardora/detailed/anchor");
        }
        anchorD: CapstoneRangingAnchor {
            @display("p=160,220;i=ardora/detailed/anchor");
        }
        deepAuv: StandardHost {
            @display("p=120,340;i=ardora/detailed/auv");
        }
        relay: CapstoneLocalizedRelay {
            @display("p=350,240;i=ardora/detailed/relay");
        }
        buoy: StandardHost {
            @display("p=580,120;i=ardora/detailed/buoy");
        }
}

network MaritimeCapstoneContention
{
    parameters:
        @display("bgb=700,420");
        @figure[airBand](type=rectangle; pos=0,0; size=700,120; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,120; size=700,300; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,120,700,120; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=240,50;is=s");
        }
        srcA: StandardHost {
            @display("p=110,330;i=ardora/detailed/sensor");
        }
        srcB: StandardHost {
            @display("p=180,350;i=ardora/detailed/sensor");
        }
        srcC: StandardHost {
            @display("p=250,330;i=ardora/detailed/sensor");
        }
        relay: StandardHost {
            @display("p=380,220;i=ardora/detailed/relay");
        }
        buoy: StandardHost {
            @display("p=560,120;i=ardora/detailed/buoy");
        }
}
