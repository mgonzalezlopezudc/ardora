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
            @display("p=260,40;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=435,40;is=s");
        }
        vessel[1]: StandardHost {
            @display("p=125,125;i=ardora/detailed/research_vessel");
        }
        buoy[1]: StandardHost {
            @display("p=395,125;i=ardora/detailed/buoy");
        }
        vehicle[1]: StandardHost {
            @display("p=260,205;i=ardora/detailed/auv");
        }
        sensor[3]: StandardHost {
            @display("p=85,295,row,175;i=ardora/detailed/sensor");
        }
}
