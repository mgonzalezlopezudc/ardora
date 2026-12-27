// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryiii;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;

network PacketPath
{
    parameters:
        int sources = default(1);
        @display("bgb=810,390,#deeaf4");
        @figure[water](type=rectangle; pos=0,98; size=555,292; fillColor=#aed6e7; lineOpacity=0; zIndex=-3);
        @figure[title](type=text; pos=27,20; text="OBSERVATORY III    /    PACKET DELIVERY"; font=Arial,15,bold; color=#123654);
        @figure[caption](type=text; pos=27,59; text="Two acoustic contacts and a wired shore link"; font=Arial,11; color=#244e69);
        @figure[guide](type=text; pos=35,300; text="01   SAMPLE                     02   STORE                      03   OFFLOAD"; font=Arial,10,bold; color=#123654);
        @figure[land](type=text; pos=644,300; text="04   DECODE"; font=Arial,10,bold; color=#123654);
    submodules:
        configurator: Ipv4NetworkConfigurator { @display("p=720,36;is=s"); }
        acousticMedium: AcousticRadioMedium { @display("p=575,36;is=s"); }
        site[sources]: StandardHost { @display("p=80,230,row,110;i=ardora/detailed/sensor"); }
        auv: StandardHost { @display("p=290,157;i=ardora/detailed/auv"); }
        buoy: StandardHost { @display("p=465,78;i=ardora/detailed/buoy"); }
        shore: StandardHost { @display("p=690,200;i=ardora/detailed/shore"); }
    connections:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
