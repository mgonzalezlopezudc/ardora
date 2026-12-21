// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritime.osg.underwater;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.visualizer.osg.scene.MaritimeOsgVisualizer;

network OceanSurvey
{
    @display("bgb=300,300");
    submodules:
        visualizer: MaritimeOsgVisualizer {
            @display("p=30,30");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=140,30");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=250,30");
        }
        vessel[1]: StandardHost {
            @display("p=51,183;i=ardora/detailed/research_vessel");
        }
        buoy[1]: StandardHost {
            @display("p=231,210;i=ardora/detailed/buoy");
        }
        vehicle[1]: StandardHost {
            @display("p=66,93;i=ardora/detailed/auv");
        }
        sensor[3]: StandardHost {
            @display("p=45,265,row,105;i=ardora/detailed/sensor");
        }
}
