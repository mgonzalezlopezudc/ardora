// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimeswarm;

import ardora.applications.dtn.BundleProtocolAgent;
import ardora.linklayer.vdes.ter.VdeTerMac;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import ardora.visualizer.osg.scene.MaritimeOsgVisualizer;

module SwarmDtnBuoy extends StandardHost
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

module SwarmDtnShore extends StandardHost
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

network MaritimeSwarmNetwork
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
        dataMule: StandardHost {
            @display("p=250,240;i=ardora/detailed/auv");
        }
        buoy: SwarmDtnBuoy {
            @display("p=420,120;i=ardora/detailed/buoy");
        }
        shore: SwarmDtnShore {
            @display("p=600,104;i=ardora/detailed/dtn_server");
        }
    connections allowunconnected:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 1ms; } <--> shore.ethg++;
}
