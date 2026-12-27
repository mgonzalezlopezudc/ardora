// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.livingocean;

import ardora.applications.maritime.MarineObservationRecorder;
import ardora.applications.maritime.OceanEstimate;

import ardora.physicallayer.wireless.acoustic.AcousticListenSchedule;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Three sampling stations share an acoustic uplink to a wired buoy.
network LivingOcean
{
    parameters:
        @display("bgb=760,415;bgg=0");
        @figure[water](type=rectangle; pos=0,170; size=760,245; fillColor=#dcf1fa; lineColor=#81bacf; zIndex=-2);
        @figure[surface](type=text; pos=25,22; text=BUOY ESTIMATES; font=Arial,10,bold; color=#175379; zIndex=-2);
        @figure[bottom](type=text; pos=25,205; text=SEABED MEASUREMENTS; font=Arial,10,bold; color=#175379; zIndex=-2);
        int stations = default(3);
        bool dutyCycle = default(false);
        bool estimateEnabled = default(true);
    submodules:
        schedule: AcousticListenSchedule if dutyCycle {
            @display("p=620,255;is=s");
            radioModule = "^.buoy.wlan[0].radio";
            initiallyListening = true;
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=533,325;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=619,325;is=s");
        }
        recorder: MarineObservationRecorder {
            @display("p=705,325;is=s");
        }
        estimate[3]: OceanEstimate if estimateEnabled {
            @display("p=110,105,row,155;i=block/table;is=s");
            sourceId = index + 1;
            gateway = "^.buoy.app[0]";
        }
        sensor[stations]: StandardHost {
            @display("p=110,310,row,155;i=ardora/detailed/sensor");
        }
        buoy: StandardHost {
            @display("p=550,145;i=ardora/detailed/buoy");
        }
        shore: StandardHost {
            @display("p=685,78;i=ardora/detailed/shore");
        }
    connections:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
