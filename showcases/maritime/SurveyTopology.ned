// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritime;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

// The hosts in telemetry.ini share an acoustic channel in both survey views.
// Each derived network adds its visualizer last. It subscribes at INITSTAGE_LOCAL,
// before the hosts emit their first positions at INITSTAGE_SINGLE_MOBILITY.
module SurveyTopology
{
    submodules:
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
